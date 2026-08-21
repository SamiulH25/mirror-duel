/* Post-FX pipeline (see post.h).
 *
 * Scene + UI render into a full-res target, then:
 *   1. bright-pass extract at half res
 *   2. two separable gaussian blur iterations (ping-pong)
 *   3. composite: scene + bloom -> exposure/ACES tonemap -> vignette ->
 *      radial chromatic aberration -> animated grain (kills gradient banding)
 *
 * Shaders are embedded: the game ships zero asset files beyond assets/icon.png,
 * and packaging must stay that way.
 */

#include "render/post.h"

#include <math.h>

static RenderTexture2D s_scene;
static RenderTexture2D s_bright_a;
static RenderTexture2D s_bright_b;
static Shader s_bright;
static Shader s_blur;
static Shader s_composite;

static int s_loc_blur_texel = -1;
static int s_loc_blur_dir = -1;
static int s_loc_comp_bloom = -1;
static int s_loc_comp_time = -1;
static int s_loc_comp_reduce = -1;

static bool s_active = false;

/* Impact pulse (md_post_impulse) + grade scales (md_post_set_grade). Both
 * feed the composite as plain scalars; defaults leave the frame identical. */
static float s_impulse;
static float s_grade_grain = 1.0f;
static float s_grade_ca = 1.0f;
static float s_grade_vign = 1.0f;
static int s_loc_comp_bloom_amt = -1;
static int s_loc_comp_ca = -1;
static int s_loc_comp_vig = -1;
static int s_loc_comp_grain = -1;

/* ---------------------------------------------------------------- shaders */

static const char *MD_FS_BRIGHT =
    "#version 330\n"
    "in vec2 fragTexCoord;\n"
    "out vec4 finalColor;\n"
    "uniform sampler2D texture0;\n"
    "float lum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }\n"
    "void main() {\n"
    "    vec3 c = texture(texture0, fragTexCoord).rgb;\n"
    "    float w = smoothstep(0.62, 0.95, lum(c));\n"
    "    finalColor = vec4(c * w, 1.0);\n"
    "}\n";

static const char *MD_FS_BLUR =
    "#version 330\n"
    "in vec2 fragTexCoord;\n"
    "out vec4 finalColor;\n"
    "uniform sampler2D texture0;\n"
    "uniform vec2 texelSize;\n"
    "uniform vec2 dir;\n"
    "void main() {\n"
    "    float w[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);\n"
    "    vec3 acc = texture(texture0, fragTexCoord).rgb * w[0];\n"
    "    for (int i = 1; i < 5; i++) {\n"
    "        vec2 off = dir * texelSize * float(i);\n"
    "        acc += texture(texture0, fragTexCoord + off).rgb * w[i];\n"
    "        acc += texture(texture0, fragTexCoord - off).rgb * w[i];\n"
    "    }\n"
    "    finalColor = vec4(acc, 1.0);\n"
    "}\n";

/* Exposure + ACES fit, then grade. Strengths arrive as CPU-composed scalars
 * (base constants x grade scales x impact pulse, reduce_flash folded in);
 * tuning lives in md_post_present. */
static const char *MD_FS_COMPOSITE =
    "#version 330\n"
    "in vec2 fragTexCoord;\n"
    "out vec4 finalColor;\n"
    "uniform sampler2D texture0;\n"
    "uniform sampler2D textureBloom;\n"
    "uniform float uTime;\n"
    "uniform float uReduce; /* 0 = full, 1 = reduced flash */\n"
    "uniform float uBloom;  /* bloom mix strength */\n"
    "uniform float uCa;     /* chromatic aberration strength */\n"
    "uniform float uVig;    /* vignette strength */\n"
    "uniform float uGrain;  /* film grain amplitude */\n"
    "vec3 aces(vec3 x) {\n"
    "    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);\n"
    "}\n"
    "float hash12(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * 0.1031);\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.x + p3.y) * p3.z);\n"
    "}\n"
    "void main() {\n"
    "    vec2 uv = fragTexCoord;\n"
    "    vec2 from_c = uv - 0.5;\n"
    "    float d2 = dot(from_c, from_c);\n"
    "    vec2 ca_off = from_c * d2 * uCa;\n"
    "    vec3 col;\n"
    "    col.r = texture(texture0, uv + ca_off).r;\n"
    "    col.g = texture(texture0, uv).g;\n"
    "    col.b = texture(texture0, uv - ca_off).b;\n"
    "    col += texture(textureBloom, uv).rgb * uBloom;\n"
    "    col *= 1.12; /* exposure before tonemap */\n"
    "    col = aces(col);\n"
    "    float aspect = 1.7777;\n"
    "    float vd = length(from_c * vec2(aspect * 0.82, 1.05));\n"
    "    float vig = 1.0 - uVig * smoothstep(0.42, 0.95, vd);\n"
    "    col *= vig;\n"
    "    float n = hash12(uv * 913.0 + fract(uTime) * 71.3) - 0.5;\n"
    "    col += n * uGrain;\n"
    "    finalColor = vec4(col, 1.0);\n"
    "}\n";

/* ------------------------------------------------------------------ util */

static bool md_post_load_shaders(void)
{
    s_bright = LoadShaderFromMemory(NULL, MD_FS_BRIGHT);
    s_blur = LoadShaderFromMemory(NULL, MD_FS_BLUR);
    s_composite = LoadShaderFromMemory(NULL, MD_FS_COMPOSITE);
    if (!IsShaderValid(s_bright) || !IsShaderValid(s_blur) || !IsShaderValid(s_composite)) {
        return false;
    }
    s_loc_blur_texel = GetShaderLocation(s_blur, "texelSize");
    s_loc_blur_dir = GetShaderLocation(s_blur, "dir");
    s_loc_comp_bloom = GetShaderLocation(s_composite, "textureBloom");
    s_loc_comp_time = GetShaderLocation(s_composite, "uTime");
    s_loc_comp_reduce = GetShaderLocation(s_composite, "uReduce");
    s_loc_comp_bloom_amt = GetShaderLocation(s_composite, "uBloom");
    s_loc_comp_ca = GetShaderLocation(s_composite, "uCa");
    s_loc_comp_vig = GetShaderLocation(s_composite, "uVig");
    s_loc_comp_grain = GetShaderLocation(s_composite, "uGrain");
    return true;
}

static void md_post_unload_targets(void)
{
    if (s_scene.id != 0) {
        UnloadRenderTexture(s_scene);
    }
    if (s_bright_a.id != 0) {
        UnloadRenderTexture(s_bright_a);
    }
    if (s_bright_b.id != 0) {
        UnloadRenderTexture(s_bright_b);
    }
    s_scene.id = 0;
    s_bright_a.id = 0;
    s_bright_b.id = 0;
}

static bool md_post_load_targets(int w, int h)
{
    md_post_unload_targets();
    s_scene = LoadRenderTexture(w, h);
    s_bright_a = LoadRenderTexture(w / 2, h / 2);
    s_bright_b = LoadRenderTexture(w / 2, h / 2);
    return IsRenderTextureValid(s_scene) && IsRenderTextureValid(s_bright_a) &&
           IsRenderTextureValid(s_bright_b);
}

/* Fullscreen blit of src into the current target/backbuffer at dst size. */
static void md_post_blit(Texture2D src, int w, int h, bool flip_y)
{
    Rectangle src_rec = {0.0f, 0.0f, (float)src.width, flip_y ? -(float)src.height
                                                              : (float)src.height};
    Rectangle dst_rec = {0.0f, 0.0f, (float)w, (float)h};
    DrawTexturePro(src, src_rec, dst_rec, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
}

static void md_post_blur_pass(int w, int h)
{
    Vector2 texel = {1.0f / (float)w, 1.0f / (float)h};
    Vector2 dirs[2] = {{1.0f, 0.0f}, {0.0f, 1.0f}};
    for (int iter = 0; iter < 2; iter++) {
        for (int axis = 0; axis < 2; axis++) {
            RenderTexture2D dst = (axis == 0) ? s_bright_b : s_bright_a;
            Texture2D src = (axis == 0) ? s_bright_a.texture : s_bright_b.texture;
            BeginTextureMode(dst);
            BeginShaderMode(s_blur);
            SetShaderValue(s_blur, s_loc_blur_texel, &texel, SHADER_UNIFORM_VEC2);
            SetShaderValue(s_blur, s_loc_blur_dir, &dirs[axis], SHADER_UNIFORM_VEC2);
            md_post_blit(src, w, h, false);
            EndShaderMode();
            EndTextureMode();
        }
    }
}

/* ------------------------------------------------------------- public API */

void md_post_sync_size(int w, int h)
{
    static int last_w = -1;
    static int last_h = -1;
    if (!s_active || (w == last_w && h == last_h)) {
        return;
    }
    if (!md_post_load_targets(w, h)) {
        TraceLog(LOG_WARNING, "POST: target resize failed; deactivating post-fx");
        md_post_unload_targets();
        s_active = false;
        return;
    }
    last_w = w;
    last_h = h;
}

void md_post_frame_begin(Color clear)
{
    if (!s_active) {
        BeginDrawing();
        ClearBackground(clear);
        return;
    }
    BeginTextureMode(s_scene);
    ClearBackground(clear);
}

void md_post_present(float reduce01)
{
    /* Impact pulse decays exponentially; idle at 0 changes nothing. */
    float dt = GetFrameTime();
    if (dt > 0.0f) {
        if (dt > 0.1f) {
            dt = 0.1f;
        }
        s_impulse *= expf(-6.0f * dt);
        if (s_impulse < 0.005f) {
            s_impulse = 0.0f;
        }
    }
    if (!s_active) {
        return;
    }
    EndTextureMode();

    const int bw = s_bright_a.texture.width;
    const int bh = s_bright_a.texture.height;

    BeginTextureMode(s_bright_a);
    BeginShaderMode(s_bright);
    md_post_blit(s_scene.texture, bw, bh, false);
    EndShaderMode();
    EndTextureMode();

    md_post_blur_pass(bw, bh);

    BeginDrawing();
    ClearBackground(BLACK);
    BeginShaderMode(s_composite);
    float t = (float)GetTime();
    float red = reduce01 < 0.0f ? 0.0f : (reduce01 > 1.0f ? 1.0f : reduce01);
    SetShaderValue(s_composite, s_loc_comp_time, &t, SHADER_UNIFORM_FLOAT);
    SetShaderValue(s_composite, s_loc_comp_reduce, &red, SHADER_UNIFORM_FLOAT);

    /* Base constants x grade scales x impact pulse, with the reduce_flash
     * damping from the old inline constants folded in per term. */
    float bloom_amt = (0.60f + (0.25f - 0.60f) * red) * (1.0f + 1.1f * s_impulse);
    float ca = 0.0045f * (1.0f - 0.75f * red) * s_grade_ca + 0.004f * s_impulse;
    float vig = (0.34f + (0.20f - 0.34f) * red) * s_grade_vign;
    float grain = (0.030f + (0.014f - 0.030f) * red) * s_grade_grain;
    SetShaderValue(s_composite, s_loc_comp_bloom_amt, &bloom_amt, SHADER_UNIFORM_FLOAT);
    SetShaderValue(s_composite, s_loc_comp_ca, &ca, SHADER_UNIFORM_FLOAT);
    SetShaderValue(s_composite, s_loc_comp_vig, &vig, SHADER_UNIFORM_FLOAT);
    SetShaderValue(s_composite, s_loc_comp_grain, &grain, SHADER_UNIFORM_FLOAT);

    /* THE frame draw: grade the scene onto the backbuffer. Without this blit
     * the target renders black and only post-present UI would be visible. */
    SetShaderValueTexture(s_composite, s_loc_comp_bloom, s_bright_a.texture);
    md_post_blit(s_scene.texture, GetScreenWidth(), GetScreenHeight(), true);
    EndShaderMode();
}

void md_post_impulse(float amount01)
{
    if (amount01 < 0.0f) {
        amount01 = 0.0f;
    }
    if (amount01 > 1.0f) {
        amount01 = 1.0f;
    }
    s_impulse += amount01;
    if (s_impulse > 1.0f) {
        s_impulse = 1.0f;
    }
}

void md_post_set_grade(float grain01, float ca01, float vign01)
{
    s_grade_grain = (grain01 < 0.0f) ? 0.0f : grain01;
    s_grade_ca = (ca01 < 0.0f) ? 0.0f : ca01;
    s_grade_vign = (vign01 < 0.0f) ? 0.0f : vign01;
}

void md_post_frame_finish(void)
{
    EndDrawing();
}

bool md_post_init(int w, int h)
{
    if (!md_post_load_shaders()) {
        TraceLog(LOG_WARNING, "POST: shader load failed; running without post-fx");
        return false;
    }
    if (!md_post_load_targets(w, h)) {
        TraceLog(LOG_WARNING, "POST: target allocation failed; running without post-fx");
        md_post_unload_targets();
        UnloadShader(s_bright);
        UnloadShader(s_blur);
        UnloadShader(s_composite);
        return false;
    }
    s_active = true;
    return true;
}

void md_post_shutdown(void)
{
    if (!s_active) {
        return;
    }
    md_post_unload_targets();
    UnloadShader(s_bright);
    UnloadShader(s_blur);
    UnloadShader(s_composite);
    s_active = false;
}
