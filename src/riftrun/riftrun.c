#include "riftrun/riftrun.h"

#include "arena/arena_def.h"
#include "audio/audio.h"
#include "core/fsutil.h"
#include "core/profile.h"
#include "core/settings.h"
#include "fight/fight.h"
#include "render/present.h"
#include "rival/rival.h"
#include "weapons/weapons.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MD_RIFTRUN_DIR "saves/riftrun"
#define MD_RIFTRUN_ACTIVE "saves/riftrun/active.md"
#define MD_RIFTRUN_META "saves/riftrun/meta.md"
#define MD_RIFTRUN_GHOST_INDEX "saves/riftrun/ghosts/index.md"
#define MD_RIFTRUN_GHOST_DIR "saves/riftrun/ghosts"

static MdRiftGhost s_ghosts[MD_RIFTRUN_GHOST_MAX];
static int s_ghost_count;
static uint32_t s_rng;

static const MdMutationDef s_muts[] = {
    {MD_MUT_R_SMALL_RING, MD_MUT_KIND_RULE, "Shrink", "Walkable radius ×0.82", false, false},
    {MD_MUT_R_TOUCH_RIM, MD_MUT_KIND_RULE, "Lip Law", "Outer band 0.75s = loss", false, false},
    {MD_MUT_R_NO_BLOCK, MD_MUT_KIND_RULE, "Open Hands", "Block ignored", false, false},
    {MD_MUT_R_SHARED_HP, MD_MUT_KIND_RULE, "Twin Vein", "One shared HP pool", false, false},
    {MD_MUT_R_SUDDEN, MD_MUT_KIND_RULE, "Ember Clock", "After 30s, next hit ends it", false, false},
    {MD_MUT_R_SHORT_TIMER, MD_MUT_KIND_RULE, "Fuse", "Round timer 45s", false, false},
    {MD_MUT_R_LOW_HP, MD_MUT_KIND_RULE, "Glass", "Start at 70% HP", false, false},
    {MD_MUT_R_NO_DASH, MD_MUT_KIND_RULE, "Rooted", "Dash disabled", false, false},
    {MD_MUT_K_ASYM, MD_MUT_KIND_KIT, "Split Arms", "Forced asymmetric kits", false, false},
    {MD_MUT_K_SWAP, MD_MUT_KIND_KIT, "Mirror Trade", "Swap weapons mid-match once", false, false},
    {MD_MUT_K_HEAVY_ONLY, MD_MUT_KIND_KIT, "Heavy Law", "Lights deal 0", false, false},
    {MD_MUT_K_LIGHT_ONLY, MD_MUT_KIND_KIT, "Needle Law", "Heavy/finisher disabled", false, false},
    {MD_MUT_K_LOCK_PIT, MD_MUT_KIND_KIT, "Claimed Floor", "Next 2 nodes locked pit", false, false},
    {MD_MUT_K_RIVAL_PICK, MD_MUT_KIND_KIT, "Mercury Choice", "Rival counters your arm", false, false},
    {MD_MUT_V_LEARN_2X, MD_MUT_KIND_RIVAL, "Echo Flood", "Next node: 2× learning", true, false},
    {MD_MUT_V_LEARN_0, MD_MUT_KIND_RIVAL, "Silence", "Next node: no learn", true, false},
    {MD_MUT_V_STEAL_DEMO, MD_MUT_KIND_RIVAL, "Theft", "Next node: steal your demos", true, false},
    {MD_MUT_V_RAGE, MD_MUT_KIND_RIVAL, "Awaken Spike", "Rival trust +0.2", false, true},
    {MD_MUT_V_SCRIPT_LOCK, MD_MUT_KIND_RIVAL, "Muscle Memory", "Next: scripted only", true, false},
    {MD_MUT_B_HEAL, MD_MUT_KIND_BOON, "Ember Mend", "Restore 25% between nodes", false, false},
    {MD_MUT_B_DASH_CD, MD_MUT_KIND_BOON, "Quickstep", "Your dash CD ×0.7", false, false},
    {MD_MUT_B_METER, MD_MUT_KIND_BOON, "Kindling", "Start fights at 40% meter", false, false},
    {MD_MUT_B_SCOUT, MD_MUT_KIND_BOON, "Peek", "See next pit + rival arm", false, false},
};

static void md_riftrun_ensure_dirs(void)
{
    md_mkdir("saves");
    md_mkdir(MD_RIFTRUN_DIR);
    md_mkdir(MD_RIFTRUN_GHOST_DIR);
}

static uint32_t md_riftrun_rng_u32(void)
{
    s_rng = s_rng * 1664525u + 1013904223u;
    return s_rng;
}

static int md_riftrun_rng_int(int lo, int hi_exclusive)
{
    if (hi_exclusive <= lo) {
        return lo;
    }
    return lo + (int)(md_riftrun_rng_u32() % (uint32_t)(hi_exclusive - lo));
}

static float md_riftrun_rng_f(void)
{
    return (float)(md_riftrun_rng_u32() & 0xFFFFFFu) / (float)0x1000000u;
}

const MdMutationDef *md_riftrun_mut_def(MdMutationId id)
{
    for (size_t i = 0; i < sizeof(s_muts) / sizeof(s_muts[0]); ++i) {
        if (s_muts[i].id == id) {
            return &s_muts[i];
        }
    }
    return &s_muts[0];
}

const char *md_riftrun_mut_name(MdMutationId id)
{
    if (id == MD_MUT_NONE) {
        return "—";
    }
    return md_riftrun_mut_def(id)->name;
}

const char *md_riftrun_mut_blurb(MdMutationId id)
{
    if (id == MD_MUT_NONE) {
        return "";
    }
    return md_riftrun_mut_def(id)->blurb;
}

bool md_riftrun_stack_has(const MdRiftRunState *rr, MdMutationId id)
{
    if (rr == NULL) {
        return false;
    }
    for (int i = 0; i < rr->stack_count; ++i) {
        if (rr->stack[i] == id) {
            return true;
        }
    }
    for (int i = 0; i < rr->next_only_count; ++i) {
        if (rr->next_only[i] == id) {
            return true;
        }
    }
    return false;
}

int md_riftrun_rage_stacks(const MdRiftRunState *rr)
{
    if (rr == NULL) {
        return 0;
    }
    int n = 0;
    for (int i = 0; i < rr->stack_count; ++i) {
        if (rr->stack[i] == MD_MUT_V_RAGE) {
            n += 1;
        }
    }
    return n;
}

void md_riftrun_init(MdRiftRunState *rr)
{
    if (rr == NULL) {
        return;
    }
    memset(rr, 0, sizeof(*rr));
    rr->rival_weapon = MD_WEAPON_EMBER_BLADES;
    rr->player_weapon = MD_WEAPON_EMBER_BLADES;
    rr->pit_lock_id = (int)MD_ARENA_CLASSIC;
}

static void md_riftrun_ghosts_clear(void)
{
    memset(s_ghosts, 0, sizeof(s_ghosts));
    s_ghost_count = 0;
}

static void md_riftrun_ghosts_load(void)
{
    md_riftrun_ghosts_clear();
    FILE *f = fopen(MD_RIFTRUN_GHOST_INDEX, "r");
    if (f == NULL) {
        return;
    }
    char line[256];
    MdRiftGhost *cur = NULL;
    while (fgets(line, sizeof(line), f) != NULL) {
        if (strncmp(line, "ghost ", 6) == 0) {
            int slot = 0;
            if (sscanf(line + 6, "%d", &slot) == 1 && slot >= 1 && slot <= MD_RIFTRUN_GHOST_MAX) {
                cur = &s_ghosts[slot - 1];
                memset(cur, 0, sizeof(*cur));
                cur->occupied = true;
                if (slot > s_ghost_count) {
                    s_ghost_count = slot;
                }
            } else {
                cur = NULL;
            }
        } else if (cur == NULL) {
            continue;
        } else if (strncmp(line, "id ", 3) == 0) {
            sscanf(line + 3, "%d", &cur->id);
        } else if (strncmp(line, "nodes_reached ", 14) == 0) {
            sscanf(line + 14, "%d", &cur->nodes_reached);
        } else if (strncmp(line, "cleared ", 8) == 0) {
            int c = 0;
            sscanf(line + 8, "%d", &c);
            cur->cleared = c != 0;
        } else if (strncmp(line, "weapon ", 7) == 0) {
            sscanf(line + 7, "%d", &cur->weapon);
        } else if (strncmp(line, "seed ", 5) == 0) {
            sscanf(line + 5, "%u", &cur->seed);
        } else if (strncmp(line, "title ", 6) == 0) {
            char tmp[256];
            snprintf(tmp, sizeof(tmp), "%s", line + 6);
            size_t n = strlen(tmp);
            while (n > 0 && (tmp[n - 1] == '\n' || tmp[n - 1] == '\r')) {
                tmp[--n] = '\0';
            }
            snprintf(cur->title, sizeof(cur->title), "%.39s", tmp);
        } else if (strncmp(line, "path ", 5) == 0) {
            char tmp[256];
            snprintf(tmp, sizeof(tmp), "%s", line + 5);
            size_t n = strlen(tmp);
            while (n > 0 && (tmp[n - 1] == '\n' || tmp[n - 1] == '\r')) {
                tmp[--n] = '\0';
            }
            snprintf(cur->weights_path, sizeof(cur->weights_path), "%.95s", tmp);
        } else if (strncmp(line, "mutations ", 10) == 0) {
            char *p = line + 10;
            cur->mutation_count = 0;
            while (*p && cur->mutation_count < MD_RIFTRUN_STACK_MAX) {
                int mid = 0;
                if (sscanf(p, "%d", &mid) == 1 && mid > 0 && mid < (int)MD_MUT_COUNT) {
                    cur->mutations[cur->mutation_count++] = (MdMutationId)mid;
                }
                while (*p && *p != ',') {
                    ++p;
                }
                if (*p == ',') {
                    ++p;
                }
            }
        }
    }
    fclose(f);
    /* Compact count */
    s_ghost_count = 0;
    for (int i = 0; i < MD_RIFTRUN_GHOST_MAX; ++i) {
        if (s_ghosts[i].occupied) {
            if (s_ghosts[i].weights_path[0] == '\0') {
                snprintf(s_ghosts[i].weights_path, sizeof(s_ghosts[i].weights_path),
                         MD_RIFTRUN_GHOST_DIR "/ghost_%02d.mdweights", i + 1);
            }
            s_ghost_count = i + 1;
        }
    }
}

static bool md_riftrun_ghosts_save(void)
{
    md_riftrun_ensure_dirs();
    FILE *f = fopen(MD_RIFTRUN_GHOST_INDEX, "w");
    if (f == NULL) {
        return false;
    }
    for (int i = 0; i < MD_RIFTRUN_GHOST_MAX; ++i) {
        const MdRiftGhost *g = &s_ghosts[i];
        if (!g->occupied) {
            continue;
        }
        fprintf(f, "ghost %d\n", i + 1);
        fprintf(f, "id %d\n", g->id);
        fprintf(f, "nodes_reached %d\n", g->nodes_reached);
        fprintf(f, "cleared %d\n", g->cleared ? 1 : 0);
        fprintf(f, "weapon %d\n", g->weapon);
        fprintf(f, "seed %u\n", g->seed);
        fprintf(f, "title %s\n", g->title[0] ? g->title : "Nameless Echo");
        fprintf(f, "path %s\n", g->weights_path);
        fprintf(f, "mutations ");
        for (int m = 0; m < g->mutation_count; ++m) {
            fprintf(f, "%s%d", m ? "," : "", (int)g->mutations[m]);
        }
        fprintf(f, "\n");
    }
    fclose(f);
    return true;
}

void md_riftrun_load_meta(MdRiftRunState *rr)
{
    if (rr == NULL) {
        return;
    }
    md_riftrun_ensure_dirs();
    md_riftrun_ghosts_load();
    FILE *f = fopen(MD_RIFTRUN_META, "r");
    if (f == NULL) {
        return;
    }
    int best = 0, clears = 0, boons = 0;
    fscanf(f, "best %d\nclears %d\nboons %d\n", &best, &clears, &boons);
    fclose(f);
    rr->best_nodes = best;
    rr->clears = clears;
    rr->boons_unlocked = boons != 0 || clears > 0;
}

static void md_riftrun_save_meta(const MdRiftRunState *rr)
{
    if (rr == NULL) {
        return;
    }
    md_riftrun_ensure_dirs();
    FILE *f = fopen(MD_RIFTRUN_META, "w");
    if (f == NULL) {
        return;
    }
    fprintf(f, "best %d\nclears %d\nboons %d\n", rr->best_nodes, rr->clears,
            rr->boons_unlocked ? 1 : 0);
    fclose(f);
}

bool md_riftrun_unlocked(const MdProfile *profile)
{
    if (profile == NULL) {
        return false;
    }
    return profile->tutorial_done || profile->matches_played >= 3;
}

static MdWeaponId md_riftrun_counter_weapon(MdWeaponId player)
{
    switch (player) {
    case MD_WEAPON_EMBER_BLADES:
        return MD_WEAPON_RIFT_GLAIVE;
    case MD_WEAPON_RIFT_GLAIVE:
        return MD_WEAPON_MERCURY_SHIELD;
    case MD_WEAPON_MERCURY_SHIELD:
        return MD_WEAPON_CINDER_BOW;
    case MD_WEAPON_CINDER_BOW:
        return MD_WEAPON_EMBER_BLADES;
    default:
        return MD_WEAPON_EMBER_BLADES;
    }
}

static int md_riftrun_rule_count(const MdRiftRunState *rr)
{
    int n = 0;
    for (int i = 0; i < rr->stack_count; ++i) {
        if (md_riftrun_mut_def(rr->stack[i])->kind == MD_MUT_KIND_RULE) {
            n += 1;
        }
    }
    return n;
}

static bool md_riftrun_owned_nonstack(const MdRiftRunState *rr, MdMutationId id)
{
    const MdMutationDef *d = md_riftrun_mut_def(id);
    if (d->stackable) {
        return false;
    }
    return md_riftrun_stack_has(rr, id);
}

static MdMutationId md_riftrun_pick_from_kind(MdRiftRunState *rr, MdMutKind kind, bool pressure)
{
    MdMutationId bag[32];
    int n = 0;
    for (size_t i = 0; i < sizeof(s_muts) / sizeof(s_muts[0]); ++i) {
        const MdMutationDef *d = &s_muts[i];
        if (d->kind != kind) {
            continue;
        }
        if (kind == MD_MUT_KIND_BOON && !rr->boons_unlocked) {
            continue;
        }
        if (md_riftrun_owned_nonstack(rr, d->id)) {
            continue;
        }
        if (pressure && kind == MD_MUT_KIND_KIT) {
            if (d->id != MD_MUT_K_HEAVY_ONLY && d->id != MD_MUT_K_LIGHT_ONLY &&
                d->id != MD_MUT_K_ASYM && d->id != MD_MUT_K_SWAP) {
                continue;
            }
        }
        bag[n++] = d->id;
        if (n >= 32) {
            break;
        }
    }
    if (n <= 0) {
        return MD_MUT_NONE;
    }
    return bag[md_riftrun_rng_int(0, n)];
}

static bool md_riftrun_offer_conflict(MdMutationId a, MdMutationId b)
{
    if ((a == MD_MUT_R_NO_BLOCK && b == MD_MUT_R_NO_DASH) ||
        (b == MD_MUT_R_NO_BLOCK && a == MD_MUT_R_NO_DASH)) {
        return true;
    }
    if ((a == MD_MUT_K_HEAVY_ONLY && b == MD_MUT_K_LIGHT_ONLY) ||
        (b == MD_MUT_K_HEAVY_ONLY && a == MD_MUT_K_LIGHT_ONLY)) {
        return true;
    }
    return false;
}

void md_riftrun_generate_offers(MdRiftRunState *rr)
{
    if (rr == NULL) {
        return;
    }
    s_rng = rr->seed ^ (uint32_t)(rr->node * 2654435761u) ^ 0xA5A5A5A5u;

    float w_rule, w_kit, w_rival, w_boon;
    if (rr->node <= 2) {
        w_rule = 0.50f;
        w_kit = 0.30f;
        w_rival = 0.15f;
        w_boon = 0.05f;
    } else if (rr->node <= 5) {
        w_rule = 0.35f;
        w_kit = 0.30f;
        w_rival = 0.25f;
        w_boon = 0.10f;
    } else {
        w_rule = 0.25f;
        w_kit = 0.30f;
        w_rival = 0.35f;
        w_boon = 0.10f;
    }
    if (!rr->boons_unlocked) {
        w_rule += w_boon * 0.5f;
        w_kit += w_boon * 0.5f;
        w_boon = 0.0f;
    }

    bool need_pressure = md_riftrun_rule_count(rr) < 2;
    bool boss_draft = (rr->node >= 7); /* after 7 and 8 wins → node is still current */
    /* After winning node N, generate offers while node == N. Boss drafts after 7 and 8. */
    boss_draft = (rr->node == 7 || rr->node == 8);

    for (int slot = 0; slot < MD_RIFTRUN_OFFER_COUNT; ++slot) {
        MdMutKind kind;
        if (slot == 0 && need_pressure) {
            kind = (md_riftrun_rng_f() < 0.65f) ? MD_MUT_KIND_RULE : MD_MUT_KIND_KIT;
        } else if (boss_draft && slot == 1) {
            kind = MD_MUT_KIND_RIVAL;
        } else {
            float r = md_riftrun_rng_f();
            float boon_cap = 0.12f;
            if (slot > 0) {
                /* at most one boon per draft */
                bool has_boon = false;
                for (int j = 0; j < slot; ++j) {
                    if (rr->offers[j] != MD_MUT_NONE &&
                        md_riftrun_mut_def(rr->offers[j])->kind == MD_MUT_KIND_BOON) {
                        has_boon = true;
                    }
                }
                if (has_boon) {
                    boon_cap = 0.0f;
                }
            }
            float sum = w_rule + w_kit + w_rival + (boon_cap > 0.0f ? w_boon : 0.0f);
            float x = r * sum;
            if (x < w_rule) {
                kind = MD_MUT_KIND_RULE;
            } else if (x < w_rule + w_kit) {
                kind = MD_MUT_KIND_KIT;
            } else if (x < w_rule + w_kit + w_rival) {
                kind = MD_MUT_KIND_RIVAL;
            } else {
                kind = MD_MUT_KIND_BOON;
            }
        }

        MdMutationId pick = MD_MUT_NONE;
        for (int attempt = 0; attempt < 12; ++attempt) {
            pick = md_riftrun_pick_from_kind(rr, kind, need_pressure && slot == 0 &&
                                                           kind == MD_MUT_KIND_KIT);
            if (pick == MD_MUT_NONE) {
                /* fallback any kind */
                pick = md_riftrun_pick_from_kind(rr, MD_MUT_KIND_RULE, false);
                if (pick == MD_MUT_NONE) {
                    pick = md_riftrun_pick_from_kind(rr, MD_MUT_KIND_KIT, false);
                }
                if (pick == MD_MUT_NONE) {
                    pick = md_riftrun_pick_from_kind(rr, MD_MUT_KIND_RIVAL, false);
                }
            }
            bool dup = false;
            bool conflict = false;
            for (int j = 0; j < slot; ++j) {
                if (rr->offers[j] == pick) {
                    dup = true;
                }
                if (md_riftrun_offer_conflict(rr->offers[j], pick)) {
                    conflict = true;
                }
            }
            if (!dup && !conflict && pick != MD_MUT_NONE) {
                break;
            }
            pick = MD_MUT_NONE;
            kind = (MdMutKind)((kind + 1) % 4);
        }
        rr->offers[slot] = pick;
    }

    /* Guarantee one rival on boss drafts */
    if (boss_draft) {
        bool has_rival = false;
        for (int i = 0; i < MD_RIFTRUN_OFFER_COUNT; ++i) {
            if (rr->offers[i] != MD_MUT_NONE &&
                md_riftrun_mut_def(rr->offers[i])->kind == MD_MUT_KIND_RIVAL) {
                has_rival = true;
            }
        }
        if (!has_rival) {
            MdMutationId r = md_riftrun_pick_from_kind(rr, MD_MUT_KIND_RIVAL, false);
            if (r != MD_MUT_NONE) {
                rr->offers[2] = r;
            }
        }
    }
}

void md_riftrun_make_title(const MdRiftRunState *rr, bool cleared, char *out, int cap)
{
    if (out == NULL || cap < 8) {
        return;
    }
    const char *tag = "Echo";
    if (md_riftrun_stack_has(rr, MD_MUT_R_TOUCH_RIM)) {
        tag = "Lip";
    } else if (md_riftrun_stack_has(rr, MD_MUT_V_LEARN_0) ||
               md_riftrun_stack_has(rr, MD_MUT_V_SCRIPT_LOCK)) {
        tag = "Silence";
    } else if (md_riftrun_stack_has(rr, MD_MUT_K_HEAVY_ONLY)) {
        tag = "Heavy";
    } else if (md_riftrun_stack_has(rr, MD_MUT_V_LEARN_2X) ||
               md_riftrun_rage_stacks(rr) > 0) {
        tag = "Flood";
    } else if (md_riftrun_stack_has(rr, MD_MUT_R_NO_BLOCK)) {
        tag = "Open";
    } else if (md_riftrun_stack_has(rr, MD_MUT_R_LOW_HP)) {
        tag = "Glass";
    } else if (md_riftrun_stack_has(rr, MD_MUT_R_SHARED_HP)) {
        tag = "Twin";
    } else if (md_riftrun_stack_has(rr, MD_MUT_K_LIGHT_ONLY)) {
        tag = "Needle";
    }

    const char *prefix = cleared ? "Cleared" : (rr->nodes_won >= 6 ? "Flooded" : "Scarred");
    snprintf(out, (size_t)cap, "%s %s", prefix, tag);
}

void md_riftrun_save_active(const MdRiftRunState *rr)
{
    if (rr == NULL || !rr->active) {
        return;
    }
    md_riftrun_ensure_dirs();
    FILE *f = fopen(MD_RIFTRUN_ACTIVE, "w");
    if (f == NULL) {
        return;
    }
    fprintf(f, "riftrun 1\n");
    fprintf(f, "seed %u\n", rr->seed);
    fprintf(f, "node %d\n", rr->node);
    fprintf(f, "nodes_won %d\n", rr->nodes_won);
    fprintf(f, "player_weapon %d\n", (int)rr->player_weapon);
    fprintf(f, "rival_weapon %d\n", (int)rr->rival_weapon);
    fprintf(f, "rival_set %d\n", rr->rival_weapon_set ? 1 : 0);
    fprintf(f, "pit_lock_rem %d\n", rr->pit_lock_remaining);
    fprintf(f, "pit_lock_id %d\n", rr->pit_lock_id);
    fprintf(f, "awaiting_draft %d\n", rr->awaiting_draft ? 1 : 0);
    fprintf(f, "steal_pending %d\n", rr->steal_pending ? 1 : 0);
    fprintf(f, "heal_bank %.2f\n", rr->heal_bank);
    fprintf(f, "stack_count %d\n", rr->stack_count);
    for (int i = 0; i < rr->stack_count; ++i) {
        fprintf(f, "s %d\n", (int)rr->stack[i]);
    }
    fprintf(f, "next_count %d\n", rr->next_only_count);
    for (int i = 0; i < rr->next_only_count; ++i) {
        fprintf(f, "n %d\n", (int)rr->next_only[i]);
    }
    fprintf(f, "pit_hist %d\n", rr->pit_history_count);
    for (int i = 0; i < rr->pit_history_count; ++i) {
        fprintf(f, "p %d\n", rr->pit_history[i]);
    }
    fclose(f);
    md_riftrun_save_meta(rr);
}

void md_riftrun_clear_active_save(void)
{
    remove(MD_RIFTRUN_ACTIVE);
}

static bool md_riftrun_load_active(MdRiftRunState *rr)
{
    FILE *f = fopen(MD_RIFTRUN_ACTIVE, "r");
    if (f == NULL || rr == NULL) {
        return false;
    }
    int ver = 0;
    if (fscanf(f, "riftrun %d\n", &ver) != 1 || ver < 1) {
        fclose(f);
        return false;
    }
    md_riftrun_init(rr);
    rr->active = true;
    int pw = 0, rw = 0, rs = 0, ad = 0, sp = 0;
    fscanf(f, "seed %u\n", &rr->seed);
    fscanf(f, "node %d\n", &rr->node);
    fscanf(f, "nodes_won %d\n", &rr->nodes_won);
    fscanf(f, "player_weapon %d\n", &pw);
    fscanf(f, "rival_weapon %d\n", &rw);
    fscanf(f, "rival_set %d\n", &rs);
    fscanf(f, "pit_lock_rem %d\n", &rr->pit_lock_remaining);
    fscanf(f, "pit_lock_id %d\n", &rr->pit_lock_id);
    fscanf(f, "awaiting_draft %d\n", &ad);
    fscanf(f, "steal_pending %d\n", &sp);
    fscanf(f, "heal_bank %f\n", &rr->heal_bank);
    rr->player_weapon = (MdWeaponId)pw;
    rr->rival_weapon = (MdWeaponId)rw;
    rr->rival_weapon_set = rs != 0;
    rr->awaiting_draft = ad != 0;
    rr->steal_pending = sp != 0;
    fscanf(f, "stack_count %d\n", &rr->stack_count);
    if (rr->stack_count < 0) {
        rr->stack_count = 0;
    }
    if (rr->stack_count > MD_RIFTRUN_STACK_MAX) {
        rr->stack_count = MD_RIFTRUN_STACK_MAX;
    }
    for (int i = 0; i < rr->stack_count; ++i) {
        int mid = 0;
        fscanf(f, "s %d\n", &mid);
        rr->stack[i] = (MdMutationId)mid;
    }
    fscanf(f, "next_count %d\n", &rr->next_only_count);
    if (rr->next_only_count < 0) {
        rr->next_only_count = 0;
    }
    if (rr->next_only_count > MD_RIFTRUN_NEXT_MAX) {
        rr->next_only_count = MD_RIFTRUN_NEXT_MAX;
    }
    for (int i = 0; i < rr->next_only_count; ++i) {
        int mid = 0;
        fscanf(f, "n %d\n", &mid);
        rr->next_only[i] = (MdMutationId)mid;
    }
    fscanf(f, "pit_hist %d\n", &rr->pit_history_count);
    if (rr->pit_history_count < 0) {
        rr->pit_history_count = 0;
    }
    if (rr->pit_history_count > MD_RIFTRUN_NODES) {
        rr->pit_history_count = MD_RIFTRUN_NODES;
    }
    for (int i = 0; i < rr->pit_history_count; ++i) {
        fscanf(f, "p %d\n", &rr->pit_history[i]);
    }
    fclose(f);
    return rr->node >= 1 && rr->node <= MD_RIFTRUN_NODES;
}

static int md_riftrun_most_used_pit(const MdRiftRunState *rr)
{
    int counts[MD_ARENA_COUNT];
    memset(counts, 0, sizeof(counts));
    for (int i = 0; i < rr->pit_history_count; ++i) {
        int id = rr->pit_history[i];
        if (id >= 0 && id < MD_ARENA_COUNT) {
            counts[id] += 1;
        }
    }
    int best = (int)MD_ARENA_CLASSIC;
    int best_n = -1;
    for (int i = 0; i < MD_ARENA_COUNT; ++i) {
        if (counts[i] > best_n) {
            best_n = counts[i];
            best = i;
        }
    }
    return best;
}

static int md_riftrun_roll_arena(MdRiftRunState *rr)
{
    if (rr->pit_lock_remaining > 0) {
        return rr->pit_lock_id;
    }
    int node = rr->node;
    int pick = (int)MD_ARENA_CLASSIC;
    switch (node) {
    case 1:
        pick = (int)MD_ARENA_CLASSIC;
        break;
    case 2:
        pick = (md_riftrun_rng_f() < 0.5f) ? (int)MD_ARENA_CAGE : (int)MD_ARENA_CLASSIC;
        break;
    case 3:
        pick = (md_riftrun_rng_f() < 0.5f) ? (int)MD_ARENA_HOLLOW_CROWN : (int)MD_ARENA_TWIN_MOATS;
        break;
    case 4:
        pick = (md_riftrun_rng_f() < 0.5f) ? (int)MD_ARENA_SPIRE_WALK : (int)MD_ARENA_SHARD_GARDEN;
        break;
    case 5:
        if (rr->pit_history_count > 0) {
            pick = rr->pit_history[rr->pit_history_count - 1];
        } else {
            pick = (int)MD_ARENA_CLASSIC;
        }
        break;
    case 6:
        pick = (int)MD_ARENA_CLASSIC;
        break;
    case 7:
        pick = md_riftrun_rng_int(0, MD_ARENA_COUNT);
        break;
    case 8:
        pick = md_riftrun_most_used_pit(rr);
        break;
    case 9:
        pick = (md_riftrun_rng_f() < 0.5f) ? (int)MD_ARENA_SPIRE_WALK : (int)MD_ARENA_HOLLOW_CROWN;
        break;
    default:
        pick = (int)MD_ARENA_CLASSIC;
        break;
    }
    return (int)md_arena_clamp_id(pick);
}

static void md_riftrun_clear_fight_stamps(MdFightState *fight)
{
    fight->rr_no_block = false;
    fight->rr_no_dash = false;
    fight->rr_heavy_only = false;
    fight->rr_light_only = false;
    fight->rr_shared_hp = false;
    fight->rr_sudden = false;
    fight->rr_lip_law = false;
    fight->rr_sudden_armed = false;
    fight->rr_weapon_swapped = false;
    fight->rr_swap_armed = false;
    fight->rr_shared_hp_val = 0.0f;
    fight->rr_shared_hp_max = 0.0f;
    fight->rr_lip_timer = 0.0f;
    fight->rr_dash_cd_mul = 1.0f;
    fight->rr_arena_radius_mul = 1.0f;
    fight->rr_meter_start = 0.0f;
    fight->rr_hp_start_frac = 1.0f;
    fight->rr_sudden_elapsed = 0.0f;
    fight->rr_rival_lip_timer = 0.0f;
}

static void md_riftrun_push_stack(MdRiftRunState *rr, MdMutationId id)
{
    const MdMutationDef *d = md_riftrun_mut_def(id);
    if (d->next_only) {
        if (rr->next_only_count < MD_RIFTRUN_NEXT_MAX) {
            rr->next_only[rr->next_only_count++] = id;
        }
        return;
    }
    if (!d->stackable && md_riftrun_stack_has(rr, id)) {
        return;
    }
    if (rr->stack_count < MD_RIFTRUN_STACK_MAX) {
        rr->stack[rr->stack_count++] = id;
    }
}

static void md_riftrun_apply_pick_side_effects(MdRiftRunState *rr, MdMutationId id)
{
    switch (id) {
    case MD_MUT_K_ASYM:
        if (!rr->rival_weapon_set) {
            rr->rival_weapon = md_riftrun_counter_weapon(rr->player_weapon);
            rr->rival_weapon_set = true;
        }
        break;
    case MD_MUT_K_RIVAL_PICK:
        rr->rival_weapon = md_riftrun_counter_weapon(rr->player_weapon);
        rr->rival_weapon_set = true;
        break;
    case MD_MUT_K_LOCK_PIT:
        rr->pit_lock_remaining = 2;
        rr->pit_lock_id = md_riftrun_rng_int(0, MD_ARENA_COUNT);
        break;
    case MD_MUT_B_HEAL:
        rr->heal_bank += 1.0f;
        break;
    default:
        break;
    }
}

void md_riftrun_apply_to_fight(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    MdRiftRunState *rr = &game->riftrun;
    MdFightState *fight = &game->fight;

    md_settings_apply_to_fight(&game->settings, fight);
    md_riftrun_clear_fight_stamps(fight);

    fight->rift_run_active = rr->active && !rr->ghost_rematch;
    fight->ghost_rematch = rr->ghost_rematch;
    fight->practice_mode = false;
    fight->practice_drill = MD_DRILL_OFF;
    fight->facet_duel = false;
    fight->tutorial_active = false;
    fight->trial_active = false;
    fight->fusion_active = false;
    fight->frozen_rival = rr->ghost_rematch;

    fight->selected_weapon = rr->player_weapon;
    if (rr->rival_weapon_set || md_riftrun_stack_has(rr, MD_MUT_K_ASYM) ||
        md_riftrun_stack_has(rr, MD_MUT_K_RIVAL_PICK)) {
        fight->rival_weapon = rr->rival_weapon;
        fight->asymmetric_weapons = (rr->rival_weapon != rr->player_weapon) ||
                                    md_riftrun_stack_has(rr, MD_MUT_K_ASYM);
    } else {
        fight->rival_weapon = rr->player_weapon;
        fight->asymmetric_weapons = false;
    }

    /* Permanent stack */
    for (int i = 0; i < rr->stack_count; ++i) {
        switch (rr->stack[i]) {
        case MD_MUT_R_SMALL_RING:
            fight->rr_arena_radius_mul = 0.82f;
            break;
        case MD_MUT_R_TOUCH_RIM:
            fight->rr_lip_law = true;
            break;
        case MD_MUT_R_NO_BLOCK:
            fight->rr_no_block = true;
            break;
        case MD_MUT_R_SHARED_HP:
            fight->rr_shared_hp = true;
            break;
        case MD_MUT_R_SUDDEN:
            fight->rr_sudden = true;
            break;
        case MD_MUT_R_SHORT_TIMER: {
            float t = fight->round_time_limit;
            if (t <= 0.0f) {
                t = 45.0f;
            } else {
                t = t * 0.60f;
                if (t < 30.0f) {
                    t = 30.0f;
                }
            }
            if (t > 45.0f) {
                t = 45.0f;
            }
            fight->round_time_limit = t;
            fight->round_time_left = t;
            break;
        }
        case MD_MUT_R_LOW_HP:
            fight->rr_hp_start_frac = 0.70f;
            break;
        case MD_MUT_R_NO_DASH:
            fight->rr_no_dash = true;
            break;
        case MD_MUT_K_ASYM:
            fight->asymmetric_weapons = true;
            break;
        case MD_MUT_K_SWAP:
            fight->rr_swap_armed = true;
            break;
        case MD_MUT_K_HEAVY_ONLY:
            fight->rr_heavy_only = true;
            break;
        case MD_MUT_K_LIGHT_ONLY:
            fight->rr_light_only = true;
            break;
        case MD_MUT_B_DASH_CD:
            fight->rr_dash_cd_mul = 0.70f;
            break;
        case MD_MUT_B_METER:
            fight->rr_meter_start = MD_FINISHER_METER_MAX * 0.40f;
            break;
        case MD_MUT_V_RAGE:
            break;
        default:
            break;
        }
    }

    /* Next-only for this node */
    int learn_mul = 1;
    bool script_only = false;
    bool steal = false;
    for (int i = 0; i < rr->next_only_count; ++i) {
        switch (rr->next_only[i]) {
        case MD_MUT_V_LEARN_2X:
            learn_mul = 2;
            break;
        case MD_MUT_V_LEARN_0:
            learn_mul = 0;
            break;
        case MD_MUT_V_STEAL_DEMO:
            steal = true;
            break;
        case MD_MUT_V_SCRIPT_LOCK:
            script_only = true;
            break;
        default:
            break;
        }
    }
    rr->next_only_count = 0;
    rr->steal_pending = steal;

    if (!rr->ghost_rematch) {
        md_rival_run_set_learn_mul(learn_mul);
        md_rival_run_set_script_only(script_only);
        md_rival_run_set_trust_bonus(0.20f * (float)md_riftrun_rage_stacks(rr));
    }

    s_rng = rr->seed ^ (uint32_t)(rr->node * 747796405u);
    int arena = md_riftrun_roll_arena(rr);
    fight->arena_id = arena;
    if (rr->pit_lock_remaining > 0) {
        rr->pit_lock_remaining -= 1;
    }
    if (rr->pit_history_count < MD_RIFTRUN_NODES) {
        rr->pit_history[rr->pit_history_count++] = arena;
    }

    /* Bo1 nodes 1-7, Bo3 nodes 8-9 */
    if (rr->ghost_rematch) {
        fight->rounds_to_win = md_settings_rounds_to_win(&game->settings);
    } else if (rr->node >= 8) {
        fight->rounds_to_win = 2;
    } else {
        fight->rounds_to_win = 1;
    }

    game->last_arena_id = arena;
}

static void md_riftrun_start_node_fight(MdGame *game)
{
    MdRiftRunState *rr = &game->riftrun;
    md_riftrun_apply_to_fight(game);
    md_fight_reset_match(&game->fight);
    /* Re-apply stamps after reset (reset preserves rift flags + stamps we add) */
    md_riftrun_apply_to_fight(game);
    /* Shared HP / start frac / meter after fighters exist */
    MdFightState *fight = &game->fight;
    float hp_max = fight->hp_max_setting > 1.0f ? fight->hp_max_setting : 100.0f;
    if (fight->rr_shared_hp) {
        fight->rr_shared_hp_max = hp_max;
        fight->rr_shared_hp_val = hp_max * fight->rr_hp_start_frac;
        fight->fighters[MD_FIGHTER_PLAYER].hp = fight->rr_shared_hp_val;
        fight->fighters[MD_FIGHTER_RIVAL].hp = fight->rr_shared_hp_val;
        fight->fighters[MD_FIGHTER_PLAYER].hp_max = fight->rr_shared_hp_max;
        fight->fighters[MD_FIGHTER_RIVAL].hp_max = fight->rr_shared_hp_max;
    } else if (fight->rr_hp_start_frac < 0.999f) {
        float start = hp_max * fight->rr_hp_start_frac;
        fight->fighters[MD_FIGHTER_PLAYER].hp = start;
        fight->fighters[MD_FIGHTER_RIVAL].hp = start;
    }
    if (fight->rr_meter_start > 0.0f) {
        fight->fighters[MD_FIGHTER_PLAYER].finisher_meter = fight->rr_meter_start;
    }
    if (fight->rr_arena_radius_mul < 0.999f) {
        fight->arena_radius *= fight->rr_arena_radius_mul;
    }
    if (rr->heal_bank > 0.0f && !rr->ghost_rematch) {
        /* Between-node heal already applied on pick; Bo3 between games once handled in tick */
    }
    md_weapon_apply_to_fighter(&fight->fighters[MD_FIGHTER_PLAYER], fight->selected_weapon);
    md_weapon_apply_to_fighter(&fight->fighters[MD_FIGHTER_RIVAL], fight->rival_weapon);
    md_riftrun_save_active(rr);
    game->scene = MD_SCENE_FIGHT;
}

bool md_riftrun_begin(MdGame *game, MdWeaponId player_weapon)
{
    if (game == NULL) {
        return false;
    }
    MdRiftRunState *rr = &game->riftrun;
    int best = rr->best_nodes;
    int clears = rr->clears;
    bool boons = rr->boons_unlocked;
    md_riftrun_init(rr);
    rr->best_nodes = best;
    rr->clears = clears;
    rr->boons_unlocked = boons || clears > 0;
    rr->active = true;
    rr->pending_armory = false;
    rr->node = 1;
    rr->nodes_won = 0;
    rr->player_weapon = player_weapon;
    rr->rival_weapon = player_weapon;
    rr->rival_weapon_set = false;
    rr->seed = (uint32_t)time(NULL) ^ (uint32_t)(game->profile.matches_played * 977u) ^
               (uint32_t)((uintptr_t)game & 0xFFFFFFFFu);

    md_rival_end_facet();
    md_rival_set_frozen(false);
    md_rival_begin_run(rr->seed);

    snprintf(game->menu.whisper, sizeof(game->menu.whisper), "Run brain seeded. Nine nodes ahead.");
    game->menu.whisper_timer = 3.0f;
    md_riftrun_start_node_fight(game);
    return true;
}

static int md_riftrun_ghost_evict_slot(void)
{
    /* Prefer empty */
    for (int i = 0; i < MD_RIFTRUN_GHOST_MAX; ++i) {
        if (!s_ghosts[i].occupied) {
            return i;
        }
    }
    /* Evict lowest nodes_reached among non-cleared */
    int best = -1;
    int best_nodes = 999;
    for (int i = 0; i < MD_RIFTRUN_GHOST_MAX; ++i) {
        if (s_ghosts[i].cleared) {
            continue;
        }
        if (s_ghosts[i].nodes_reached < best_nodes) {
            best_nodes = s_ghosts[i].nodes_reached;
            best = i;
        }
    }
    if (best >= 0) {
        return best;
    }
    /* All cleared protected — overwrite lowest anyway */
    best = 0;
    best_nodes = s_ghosts[0].nodes_reached;
    for (int i = 1; i < MD_RIFTRUN_GHOST_MAX; ++i) {
        if (s_ghosts[i].nodes_reached < best_nodes) {
            best_nodes = s_ghosts[i].nodes_reached;
            best = i;
        }
    }
    return best;
}

static void md_riftrun_save_ghost(MdGame *game, bool cleared)
{
    MdRiftRunState *rr = &game->riftrun;
    if (rr->nodes_won < 1 && !cleared) {
        /* Fail after node ≥2 means nodes_won >= 1; node 1 fail skips ghost */
        if (rr->node < 2) {
            return;
        }
    }
    md_riftrun_ensure_dirs();
    md_riftrun_ghosts_load();
    int slot = md_riftrun_ghost_evict_slot();
    MdRiftGhost *g = &s_ghosts[slot];
    memset(g, 0, sizeof(*g));
    g->occupied = true;
    g->id = slot + 1;
    g->nodes_reached = cleared ? MD_RIFTRUN_NODES : rr->node;
    g->cleared = cleared;
    g->weapon = (int)rr->player_weapon;
    g->seed = rr->seed;
    g->mutation_count = rr->stack_count;
    if (g->mutation_count > MD_RIFTRUN_STACK_MAX) {
        g->mutation_count = MD_RIFTRUN_STACK_MAX;
    }
    memcpy(g->mutations, rr->stack, sizeof(MdMutationId) * (size_t)g->mutation_count);
    md_riftrun_make_title(rr, cleared, g->title, (int)sizeof(g->title));
    snprintf(g->weights_path, sizeof(g->weights_path), MD_RIFTRUN_GHOST_DIR "/ghost_%02d.mdweights",
             slot + 1);
    md_rival_run_save_ghost_weights(g->weights_path);
    if (slot + 1 > s_ghost_count) {
        s_ghost_count = slot + 1;
    }
    md_riftrun_ghosts_save();

    snprintf(game->menu.whisper, sizeof(game->menu.whisper), "Run Ghost saved — %s", g->title);
    game->menu.whisper_timer = 4.5f;
}

static void md_riftrun_end_run(MdGame *game, bool cleared, bool save_ghost)
{
    MdRiftRunState *rr = &game->riftrun;
    if (rr->nodes_won > rr->best_nodes) {
        rr->best_nodes = rr->nodes_won;
    }
    if (cleared) {
        rr->nodes_won = MD_RIFTRUN_NODES;
        if (rr->nodes_won > rr->best_nodes) {
            rr->best_nodes = rr->nodes_won;
        }
        rr->clears += 1;
        rr->boons_unlocked = true;
        game->profile.riftrun_cleared = true;
        if (!game->profile.whisper_riftrun_seen) {
            game->profile.whisper_riftrun_seen = true;
            snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                     "Rift Run cleared. Boons stir in the bag.");
            game->menu.whisper_timer = 5.0f;
        }
        md_profile_save(&game->profile);
    }
    if (save_ghost && (cleared || rr->node >= 2)) {
        md_riftrun_save_ghost(game, cleared);
    }
    md_riftrun_save_meta(rr);
    md_riftrun_clear_active_save();
    md_rival_end_run();
    md_rival_set_frozen(false);
    game->fight.rift_run_active = false;
    game->fight.ghost_rematch = false;
    md_riftrun_clear_fight_stamps(&game->fight);
    rr->active = false;
    rr->ended = true;
    rr->cleared = cleared;
    rr->awaiting_draft = false;
    rr->ghost_rematch = false;
}

void md_riftrun_abort_to_hub(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    if (game->riftrun.active && !game->riftrun.ghost_rematch) {
        md_riftrun_end_run(game, false, true);
    } else if (game->riftrun.ghost_rematch) {
        md_rival_end_run();
        md_rival_set_frozen(false);
        game->riftrun.ghost_rematch = false;
        game->riftrun.active = false;
        game->fight.ghost_rematch = false;
        game->fight.rift_run_active = false;
        game->fight.frozen_rival = false;
        md_riftrun_clear_fight_stamps(&game->fight);
    }
    game->scene = MD_SCENE_MENU;
}

bool md_riftrun_on_match_over(MdGame *game)
{
    if (game == NULL) {
        return false;
    }
    MdRiftRunState *rr = &game->riftrun;
    if (rr->ghost_rematch) {
        md_rival_end_run();
        md_rival_set_frozen(false);
        rr->ghost_rematch = false;
        rr->active = false;
        game->fight.ghost_rematch = false;
        game->fight.rift_run_active = false;
        game->fight.frozen_rival = false;
        game->match_over.cursor = MD_MATCH_OVER_HUB;
        return true;
    }
    if (!rr->active) {
        return false;
    }

    bool player_won = (game->fight.match_winner == MD_FIGHTER_PLAYER);
    if (rr->steal_pending) {
        md_rival_run_steal_burst();
        rr->steal_pending = false;
    }

    if (!player_won) {
        md_riftrun_end_run(game, false, true);
        game->match_over.cursor = MD_MATCH_OVER_HUB;
        return true;
    }

    rr->nodes_won = rr->node;
    if (rr->node >= MD_RIFTRUN_NODES) {
        md_riftrun_end_run(game, true, true);
        game->match_over.cursor = MD_MATCH_OVER_HUB;
        return true;
    }

    /* Win nodes 1-8 → draft */
    rr->awaiting_draft = true;
    md_riftrun_generate_offers(rr);
    md_riftrun_save_active(rr);
    game->match_over.cursor = MD_MATCH_OVER_RIFT_DRAFT;
    return true;
}

bool md_riftrun_pick_offer(MdGame *game, int offer_index)
{
    if (game == NULL || offer_index < 0 || offer_index >= MD_RIFTRUN_OFFER_COUNT) {
        return false;
    }
    MdRiftRunState *rr = &game->riftrun;
    MdMutationId id = rr->offers[offer_index];
    if (id == MD_MUT_NONE) {
        return false;
    }
    md_riftrun_push_stack(rr, id);
    md_riftrun_apply_pick_side_effects(rr, id);

    /* Soft heal between nodes */
    if (rr->heal_bank > 0.0f) {
        rr->heal_bank -= 1.0f;
        /* Applied visually next fight via hp start — also bump frac temporarily */
    }

    rr->awaiting_draft = false;
    rr->node += 1;
    rr->offers[0] = rr->offers[1] = rr->offers[2] = MD_MUT_NONE;
    md_riftrun_start_node_fight(game);
    return true;
}

bool md_riftrun_filter_damage(MdFightState *fight, float *damage, int attacker_id)
{
    (void)attacker_id;
    if (fight == NULL || damage == NULL || !fight->rift_run_active) {
        return false;
    }
    if (fight->rr_sudden && fight->rr_sudden_armed && *damage > 0.01f) {
        *damage = 9999.0f;
        return true;
    }
    if (fight->rr_shared_hp && *damage > 0.0f) {
        fight->rr_shared_hp_val -= *damage;
        if (fight->rr_shared_hp_val < 0.0f) {
            fight->rr_shared_hp_val = 0.0f;
        }
        fight->fighters[MD_FIGHTER_PLAYER].hp = fight->rr_shared_hp_val;
        fight->fighters[MD_FIGHTER_RIVAL].hp = fight->rr_shared_hp_val;
        return fight->rr_shared_hp_val <= 0.0f;
    }
    return false;
}

void md_riftrun_tick(MdGame *game, float dt)
{
    if (game == NULL || !game->riftrun.active || game->scene != MD_SCENE_FIGHT) {
        return;
    }
    MdFightState *fight = &game->fight;
    if (fight->round_over || fight->match_over) {
        return;
    }
    if (fight->present.phase != MD_PRESENT_FIGHTING) {
        return;
    }

    /* Sudden death arm after 30s of fighting */
    if (fight->rr_sudden && !fight->rr_sudden_armed) {
        fight->rr_sudden_elapsed += dt;
        if (fight->rr_sudden_elapsed >= 30.0f) {
            fight->rr_sudden_armed = true;
            md_audio_play(MD_SFX_CRYSTALLIZE);
        }
    }

    /* Lip Law — outer 1.2u band for 0.75s continuous = round loss */
    if (fight->rr_lip_law) {
        MdFighter *p = &fight->fighters[MD_FIGHTER_PLAYER];
        MdFighter *r = &fight->fighters[MD_FIGHTER_RIVAL];
        float rad = fight->arena_radius;
        float band = 1.2f;
        float pr = sqrtf(p->position.x * p->position.x + p->position.z * p->position.z);
        float rival_r = sqrtf(r->position.x * r->position.x + r->position.z * r->position.z);
        if (pr >= (rad - band)) {
            fight->rr_lip_timer += dt;
        } else {
            fight->rr_lip_timer = 0.0f;
        }
        if (rival_r >= (rad - band)) {
            fight->rr_rival_lip_timer += dt;
        } else {
            fight->rr_rival_lip_timer = 0.0f;
        }
        if (fight->rr_lip_timer >= 0.75f) {
            if (!fight->round_over) {
                fight->round_over = true;
                fight->round_winner = (int)MD_FIGHTER_RIVAL;
                fight->ko_fighter = (int)MD_FIGHTER_PLAYER;
                fight->round_end_timer = 1.5f;
                md_present_begin_ko(fight, (int)MD_FIGHTER_RIVAL);
            }
        } else if (fight->rr_rival_lip_timer >= 0.75f) {
            if (!fight->round_over) {
                fight->round_over = true;
                fight->round_winner = (int)MD_FIGHTER_PLAYER;
                fight->ko_fighter = (int)MD_FIGHTER_RIVAL;
                fight->round_end_timer = 1.5f;
                md_present_begin_ko(fight, (int)MD_FIGHTER_PLAYER);
            }
        }
    }

    /* Mirror Trade: at 50% clock or first blood */
    if (fight->rr_swap_armed && !fight->rr_weapon_swapped) {
        bool swap = false;
        if (fight->round_time_limit > 0.0f &&
            fight->round_time_left <= fight->round_time_limit * 0.5f) {
            swap = true;
        }
        float hp_max = fight->hp_max_setting > 1.0f ? fight->hp_max_setting : 100.0f;
        if (fight->fighters[MD_FIGHTER_PLAYER].hp < hp_max - 0.5f ||
            fight->fighters[MD_FIGHTER_RIVAL].hp < hp_max - 0.5f) {
            swap = true;
        }
        if (swap) {
            MdWeaponId pw = fight->selected_weapon;
            MdWeaponId rw = fight->rival_weapon;
            fight->selected_weapon = rw;
            fight->rival_weapon = pw;
            fight->asymmetric_weapons = true;
            md_weapon_apply_to_fighter(&fight->fighters[MD_FIGHTER_PLAYER], rw);
            md_weapon_apply_to_fighter(&fight->fighters[MD_FIGHTER_RIVAL], pw);
            fight->fighters[MD_FIGHTER_PLAYER].weapon = rw;
            fight->fighters[MD_FIGHTER_RIVAL].weapon = pw;
            fight->rr_weapon_swapped = true;
            fight->rr_swap_armed = false;
        }
    }
}

int md_riftrun_ghost_count(void)
{
    int n = 0;
    for (int i = 0; i < MD_RIFTRUN_GHOST_MAX; ++i) {
        if (s_ghosts[i].occupied) {
            n += 1;
        }
    }
    return n;
}

const MdRiftGhost *md_riftrun_ghost_at(int index)
{
    int seen = 0;
    for (int i = 0; i < MD_RIFTRUN_GHOST_MAX; ++i) {
        if (!s_ghosts[i].occupied) {
            continue;
        }
        if (seen == index) {
            return &s_ghosts[i];
        }
        seen += 1;
    }
    return NULL;
}

bool md_riftrun_begin_ghost(MdGame *game, int ghost_index)
{
    const MdRiftGhost *g = md_riftrun_ghost_at(ghost_index);
    if (game == NULL || g == NULL) {
        return false;
    }
    MdRiftRunState *rr = &game->riftrun;
    int best = rr->best_nodes;
    int clears = rr->clears;
    bool boons = rr->boons_unlocked;
    md_riftrun_init(rr);
    rr->best_nodes = best;
    rr->clears = clears;
    rr->boons_unlocked = boons;
    rr->active = true;
    rr->ghost_rematch = true;
    rr->ghost_face_id = g->id;
    rr->node = 1;
    rr->player_weapon = (MdWeaponId)g->weapon;
    rr->rival_weapon = rr->player_weapon;
    rr->seed = g->seed;
    rr->stack_count = g->mutation_count;
    memcpy(rr->stack, g->mutations, sizeof(MdMutationId) * (size_t)g->mutation_count);

    md_rival_end_facet();
    md_rival_begin_run(g->seed);
    if (!md_rival_run_load_ghost_weights(g->weights_path)) {
        md_rival_end_run();
        rr->active = false;
        rr->ghost_rematch = false;
        return false;
    }
    md_rival_set_frozen(true);
    md_rival_run_set_learn_mul(0);
    md_rival_run_set_script_only(false);
    md_riftrun_start_node_fight(game);
    game->fight.frozen_rival = true;
    game->fight.ghost_rematch = true;
    game->fight.rift_run_active = false; /* no train */
    return true;
}

bool md_riftrun_crash_save_exists(void)
{
    FILE *f = fopen(MD_RIFTRUN_ACTIVE, "r");
    if (f == NULL) {
        return false;
    }
    fclose(f);
    return true;
}

bool md_riftrun_continue(MdGame *game)
{
    if (game == NULL) {
        return false;
    }
    MdRiftRunState meta = game->riftrun;
    if (!md_riftrun_load_active(&game->riftrun)) {
        return false;
    }
    game->riftrun.best_nodes = meta.best_nodes;
    game->riftrun.clears = meta.clears;
    game->riftrun.boons_unlocked = meta.boons_unlocked || game->profile.riftrun_cleared;
    s_rng = game->riftrun.seed;
    md_rival_end_facet();
    md_rival_set_frozen(false);
    md_rival_begin_run(game->riftrun.seed);
    md_rival_run_load_ghost_weights("saves/riftrun/run_brain.mdweights");
    snprintf(game->menu.whisper, sizeof(game->menu.whisper), "Run resumed — node %d.",
             game->riftrun.node);
    game->menu.whisper_timer = 3.0f;
    if (game->riftrun.awaiting_draft) {
        md_riftrun_generate_offers(&game->riftrun);
        game->riftrun.draft_cursor = 0;
        game->scene = MD_SCENE_RIFT_DRAFT;
        return true;
    }
    md_riftrun_start_node_fight(game);
    return true;
}

bool md_riftrun_try_resume(MdGame *game)
{
    /* Never cold-jump into a fight from boot — surface a whisper and let Hub → Rift Run. */
    if (game == NULL || !md_riftrun_crash_save_exists()) {
        return false;
    }
    snprintf(game->menu.whisper, sizeof(game->menu.whisper),
             "A Rift Run waits. Open Rift Run to continue.");
    game->menu.whisper_timer = 5.0f;
    return false;
}
