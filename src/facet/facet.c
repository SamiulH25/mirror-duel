#include "facet/facet.h"

#include "arena/arena_def.h"
#include "nn/mlp.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "core/fsutil.h"

static void md_facet_ensure_dir(void)
{
    struct stat st;
    if (stat("saves", &st) != 0) {
        md_mkdir("saves");
    }
    if (stat(MD_FACET_DIR, &st) != 0) {
        md_mkdir(MD_FACET_DIR);
    }
}

void md_facet_collection_init(MdFacetCollection *c)
{
    if (c == NULL) {
        return;
    }
    memset(c, 0, sizeof(*c));
    c->pending_arch = (int)MD_FACET_NONE;
    c->invite_slot = -1;
    c->active_slot = -1;
}

const char *md_facet_archetype_title(MdFacetArchetype arch)
{
    /* RF6: Imprint Scar mount labels (habit name, not class name). */
    switch (arch) {
    case MD_FACET_RUSH:
        return "Rush Mount";
    case MD_FACET_CAMP:
        return "Camp Mount";
    case MD_FACET_EDGE:
        return "Panic-Swap Mount";
    case MD_FACET_WALL:
        return "Wall Mount";
    case MD_FACET_LONG_ARM:
        return "Bow Mount";
    case MD_FACET_APEX_SCAR:
        return "Apex Scar";
    case MD_FACET_HOLLOW_ECHO:
        return "Hollow Echo";
    default:
        return "Imprint Scar";
    }
}

const char *md_facet_archetype_whisper(MdFacetArchetype arch)
{
    switch (arch) {
    case MD_FACET_RUSH:
        return "Imprint Scar filed — Rush Mount.";
    case MD_FACET_CAMP:
        return "Imprint Scar filed — Camp Mount.";
    case MD_FACET_EDGE:
        return "Imprint Scar filed — Panic-Swap Mount.";
    case MD_FACET_WALL:
        return "Imprint Scar filed — Wall Mount.";
    case MD_FACET_LONG_ARM:
        return "Imprint Scar filed — Bow Mount.";
    case MD_FACET_APEX_SCAR:
        return "You cut the apex. A scar remains.";
    case MD_FACET_HOLLOW_ECHO:
        return "After Purge, something still listens.";
    default:
        return "The lattice kept a habit.";
    }
}

void md_habits_reset(MdMatchHabits *h)
{
    if (h != NULL) {
        memset(h, 0, sizeof(*h));
    }
}

void md_habits_sample(MdMatchHabits *h, const MdFightState *fight, const MdIntent *player_intent)
{
    if (h == NULL || fight == NULL || player_intent == NULL) {
        return;
    }
    if (fight->present.phase != MD_PRESENT_FIGHTING || fight->round_over ||
        fight->hitstop_timer > 0.0f) {
        return;
    }

    const MdFighter *p = &fight->fighters[MD_FIGHTER_PLAYER];
    const MdFighter *r = &fight->fighters[MD_FIGHTER_RIVAL];
    float dx = p->position.x - r->position.x;
    float dz = p->position.z - r->position.z;
    float dist = sqrtf(dx * dx + dz * dz);
    h->dist_sum += dist;
    h->samples += 1;

    if (player_intent->dash) {
        h->dash_presses += 1;
    }
    if (dist < 3.2f) {
        h->near_ticks += 1;
        if (player_intent->light) {
            h->light_near += 1;
        }
    }
    if (player_intent->heavy || player_intent->heavy_held) {
        h->heavy_presses += 1;
    }
    if (player_intent->block) {
        h->block_ticks += 1;
    }
    if (p->weapon == MD_WEAPON_CINDER_BOW && p->attack.phase == MD_PHASE_CHARGE) {
        h->bow_charge_ticks += 1;
    }

    float horiz = sqrtf(p->position.x * p->position.x + p->position.z * p->position.z);
    float rim = fight->arena_radius > 1.0f ? fight->arena_radius : MD_ARENA_RADIUS;
    /* Slightly inside the kill lip — Spire / Classic rim hunters register. */
    if (horiz > rim * 0.68f) {
        h->edge_ticks += 1;
    }
}

static float md_habits_avg_dist(const MdMatchHabits *h)
{
    if (h == NULL || h->samples <= 0) {
        return 0.0f;
    }
    return h->dist_sum / (float)h->samples;
}

/*
 * Habit detectors — tuned so ~5–10 normal live matches can birth one facet.
 * Rush + Edge are preferred (lower bar + small score bias). Camp/Wall/Long Arm
 * need a clearer signature so casual matches do not crystallize every time.
 *
 * Rough rates at 60 Hz over a full bout (~2–6k fighting samples):
 *   Rush: near≥20% or (dash≥10% & near≥12%); score ≈ dash*1.6 + near*2.0
 *   Edge: edge≥14% or (ring-out & edge≥8%); score ≈ edge*2.2 + min(ro,2)*0.18
 *   Wall / Camp / Long Arm: higher absolute thresholds (~0.55+)
 */
static MdFacetArchetype md_facet_detect(const MdFightState *fight, const MdMatchHabits *h,
                                        const MdProfile *profile)
{
    /* ~4s of live fighting minimum — short stare/KO scraps stay quiet. */
    if (fight == NULL || h == NULL || h->samples < 240) {
        return MD_FACET_NONE;
    }

    if (fight->match_winner == MD_FIGHTER_PLAYER && fight->rival_awakening >= 3) {
        return MD_FACET_APEX_SCAR;
    }

    float avg = md_habits_avg_dist(h);
    float samples = (float)h->samples;
    float dash_rate = (float)h->dash_presses / samples;
    float near_rate = (float)h->near_ticks / samples;
    float poke_rate = (float)h->light_near / samples;
    float block_rate = (float)h->block_ticks / samples;
    float edge_rate = (float)h->edge_ticks / samples;
    float charge_rate = (float)h->bow_charge_ticks / samples;
    float heavy_rate = (float)h->heavy_presses / samples;
    int ring_outs = h->ring_outs_by_player;
    if (ring_outs > 2) {
        ring_outs = 2;
    }

    float rush = 0.0f;
    if (near_rate >= 0.20f || (dash_rate >= 0.10f && near_rate >= 0.12f)) {
        rush = dash_rate * 1.6f + near_rate * 2.0f + poke_rate * 4.0f + 0.06f; /* Rush bias */
    }

    float camp = 0.0f;
    if (fight->selected_weapon == MD_WEAPON_CINDER_BOW && charge_rate >= 0.08f && avg >= 5.5f) {
        camp = charge_rate * 2.8f + (avg > 6.5f ? 0.30f : 0.12f);
    }

    float edge = 0.0f;
    if (edge_rate >= 0.14f || (ring_outs >= 1 && edge_rate >= 0.08f)) {
        edge = edge_rate * 2.2f + (float)ring_outs * 0.18f + 0.05f; /* Edge bias */
    }

    float wall = 0.0f;
    if (block_rate >= 0.18f) {
        wall = block_rate * 2.2f;
        if (fight->selected_weapon == MD_WEAPON_MERCURY_SHIELD) {
            wall += 0.20f;
        }
    }

    float long_arm = 0.0f;
    if (fight->selected_weapon == MD_WEAPON_RIFT_GLAIVE && heavy_rate >= 0.06f && avg > 3.8f &&
        avg < 8.5f) {
        long_arm = 0.28f + heavy_rate * 1.8f + (avg > 4.5f && avg < 7.5f ? 0.22f : 0.0f);
    }

    /* Preferred pair clears a bit easier; others need a sharper habit. */
    const float thresh_rush_edge = 0.48f;
    const float thresh_other = 0.56f;
    MdFacetArchetype best = MD_FACET_NONE;
    float best_s = 0.0f;

    if (rush >= thresh_rush_edge && rush > best_s) {
        best_s = rush;
        best = MD_FACET_RUSH;
    }
    if (edge >= thresh_rush_edge && edge > best_s) {
        best_s = edge;
        best = MD_FACET_EDGE;
    }
    if (camp >= thresh_other && camp > best_s) {
        best_s = camp;
        best = MD_FACET_CAMP;
    }
    if (wall >= thresh_other && wall > best_s) {
        best_s = wall;
        best = MD_FACET_WALL;
    }
    if (long_arm >= thresh_other && long_arm > best_s) {
        best = MD_FACET_LONG_ARM;
    }

    (void)profile;
    return best;
}

static bool md_facet_match_is_strong(const MdFightState *fight, const MdMatchHabits *h)
{
    if (fight == NULL || h == NULL || h->samples < 360) {
        return false;
    }
    if (fight->match_winner == MD_FIGHTER_PLAYER) {
        return true;
    }
    float samples = (float)h->samples;
    float near_rate = (float)h->near_ticks / samples;
    float edge_rate = (float)h->edge_ticks / samples;
    return near_rate >= 0.22f || edge_rate >= 0.16f;
}

int md_facet_find_slot(const MdFacetCollection *c, MdFacetArchetype arch)
{
    if (c == NULL || arch == MD_FACET_NONE) {
        return -1;
    }
    for (int i = 0; i < MD_FACET_MAX; ++i) {
        if (c->slots[i].occupied && c->slots[i].arch == arch) {
            return i;
        }
    }
    return -1;
}

static int md_facet_alloc_slot(MdFacetCollection *c, MdFacetArchetype arch)
{
    int same = md_facet_find_slot(c, arch);
    if (same >= 0) {
        return same;
    }
    for (int i = 0; i < MD_FACET_MAX; ++i) {
        if (!c->slots[i].occupied) {
            return i;
        }
    }
    int victim = 0;
    uint32_t oldest = UINT32_MAX;
    for (int i = 0; i < MD_FACET_MAX; ++i) {
        if (c->slots[i].arch == MD_FACET_APEX_SCAR || c->slots[i].arch == MD_FACET_HOLLOW_ECHO) {
            continue;
        }
        if (c->slots[i].born_at_match < oldest) {
            oldest = c->slots[i].born_at_match;
            victim = i;
        }
    }
    return victim;
}

bool md_facet_save_weights(const MdFacetSlot *slot, const MdMlp *net)
{
    if (slot == NULL || net == NULL || slot->weights_path[0] == '\0') {
        return false;
    }
    md_facet_ensure_dir();
    return md_mlp_save(net, slot->weights_path);
}

bool md_facet_load_weights(const MdFacetSlot *slot, MdMlp *out)
{
    if (slot == NULL || out == NULL || !slot->occupied) {
        return false;
    }
    return md_mlp_load(out, slot->weights_path);
}

void md_facet_mark_defeated(MdFacetCollection *c, int slot)
{
    if (c == NULL || slot < 0 || slot >= MD_FACET_MAX || !c->slots[slot].occupied) {
        return;
    }
    c->slots[slot].defeated = true;
    md_facet_collection_save(c);
}

bool md_facet_cycle_invite(MdFacetCollection *c, int dir)
{
    if (c == NULL || dir == 0 || md_facet_owned_count(c) < 2) {
        return false;
    }
    int step = (dir > 0) ? 1 : -1;
    int start = c->invite_slot;
    if (start < 0 || start >= MD_FACET_MAX || !c->slots[start].occupied) {
        start = 0;
    }
    int i = start;
    for (int n = 0; n < MD_FACET_MAX; ++n) {
        i += step;
        if (i < 0) {
            i = MD_FACET_MAX - 1;
        } else if (i >= MD_FACET_MAX) {
            i = 0;
        }
        if (c->slots[i].occupied) {
            c->invite_slot = i;
            md_facet_collection_save(c);
            return true;
        }
    }
    return false;
}

int md_facet_build_fusion_queue(const MdFacetCollection *c, int *out_slots, int out_cap)
{
    if (c == NULL || out_slots == NULL || out_cap <= 0) {
        return 0;
    }
    int n = 0;
    for (int i = 0; i < MD_FACET_MAX && n < out_cap; ++i) {
        if (c->slots[i].occupied) {
            out_slots[n++] = i;
        }
    }
    if (n < 2) {
        return 0;
    }
    return n;
}

MdFacetArchetype md_facet_maybe_crystallize(MdFacetCollection *c, const MdMlp *live_net,
                                            const MdFightState *fight, const MdMatchHabits *habits,
                                            const MdProfile *profile)
{
    if (c == NULL || live_net == NULL || fight == NULL || habits == NULL) {
        return MD_FACET_NONE;
    }
    if (fight->practice_mode || fight->frozen_rival || fight->facet_duel || fight->trial_active ||
        fight->fusion_active) {
        return MD_FACET_NONE;
    }

    MdFacetArchetype arch = MD_FACET_NONE;
    /* Apex Scar still wins over Hollow Echo when earned. */
    if (fight->match_winner == MD_FIGHTER_PLAYER && fight->rival_awakening >= 3) {
        arch = MD_FACET_APEX_SCAR;
    } else if (profile != NULL && profile->shatter_scar &&
               md_facet_find_slot(c, MD_FACET_HOLLOW_ECHO) < 0 &&
               md_facet_match_is_strong(fight, habits)) {
        /* After Shatter-with-facets: next strong live bout leaves a Hollow Echo once. */
        arch = MD_FACET_HOLLOW_ECHO;
    } else {
        arch = md_facet_detect(fight, habits, profile);
    }
    if (arch == MD_FACET_NONE) {
        return MD_FACET_NONE;
    }

    int slot = md_facet_alloc_slot(c, arch);
    if (slot < 0 || slot >= MD_FACET_MAX) {
        return MD_FACET_NONE;
    }

    bool first = (md_facet_owned_count(c) == 0);
    MdFacetSlot *s = &c->slots[slot];
    bool was = s->occupied;
    memset(s, 0, sizeof(*s));
    s->occupied = true;
    s->arch = arch;
    snprintf(s->title, sizeof(s->title), "%s", md_facet_archetype_title(arch));
    s->weapon = (int)fight->selected_weapon;
    s->arena_id = fight->arena_id;
    s->born_at_match = profile != NULL ? profile->matches_played : 0;
    s->defeated = false;
    snprintf(s->weights_path, sizeof(s->weights_path), MD_FACET_DIR "/slot_%d.mdweights", slot);

    if (!md_facet_save_weights(s, live_net)) {
        s->occupied = false;
        return MD_FACET_NONE;
    }

    (void)was;
    c->count = md_facet_owned_count(c);
    if (first) {
        c->first_crack = true;
    }
    c->pending_arch = (int)arch;
    c->invite_slot = slot;
    md_facet_collection_save(c);
    return arch;
}

bool md_facet_any_owned(const MdFacetCollection *c)
{
    return md_facet_owned_count(c) > 0;
}

int md_facet_owned_count(const MdFacetCollection *c)
{
    if (c == NULL) {
        return 0;
    }
    int n = 0;
    for (int i = 0; i < MD_FACET_MAX; ++i) {
        if (c->slots[i].occupied) {
            n += 1;
        }
    }
    return n;
}

bool md_facet_collection_save(const MdFacetCollection *c)
{
    if (c == NULL) {
        return false;
    }
    md_facet_ensure_dir();
    FILE *f = fopen(MD_FACET_INDEX_PATH, "w");
    if (f == NULL) {
        return false;
    }
    fprintf(f, "facet_index 1\n");
    fprintf(f, "count %d\n", md_facet_owned_count(c));
    fprintf(f, "first_crack %u\n", c->first_crack ? 1u : 0u);
    fprintf(f, "invite_slot %d\n", c->invite_slot);
    for (int i = 0; i < MD_FACET_MAX; ++i) {
        const MdFacetSlot *s = &c->slots[i];
        fprintf(f, "slot %d %d %d %d %d %u %u\n", i, s->occupied ? 1 : 0, (int)s->arch, s->weapon,
                s->arena_id, s->born_at_match, s->defeated ? 1u : 0u);
    }
    fclose(f);
    return true;
}

bool md_facet_collection_load(MdFacetCollection *c)
{
    if (c == NULL) {
        return false;
    }
    md_facet_collection_init(c);
    FILE *f = fopen(MD_FACET_INDEX_PATH, "r");
    if (f == NULL) {
        return false;
    }
    int ver = 0;
    if (fscanf(f, "facet_index %d\n", &ver) != 1 || ver < 1) {
        fclose(f);
        return false;
    }
    unsigned crack = 0;
    int count_ignored = 0;
    fscanf(f, "count %d\n", &count_ignored);
    fscanf(f, "first_crack %u\n", &crack);
    fscanf(f, "invite_slot %d\n", &c->invite_slot);
    c->first_crack = crack != 0;
    for (int i = 0; i < MD_FACET_MAX; ++i) {
        int idx = 0, occ = 0, arch = 0, weapon = 0, arena = 0;
        unsigned born = 0, def = 0;
        if (fscanf(f, "slot %d %d %d %d %d %u %u\n", &idx, &occ, &arch, &weapon, &arena, &born,
                   &def) != 7) {
            break;
        }
        if (idx < 0 || idx >= MD_FACET_MAX) {
            continue;
        }
        MdFacetSlot *s = &c->slots[idx];
        s->occupied = occ != 0;
        s->arch = (MdFacetArchetype)arch;
        s->weapon = weapon;
        s->arena_id = arena;
        s->born_at_match = born;
        s->defeated = def != 0;
        if (s->occupied) {
            snprintf(s->title, sizeof(s->title), "%s", md_facet_archetype_title(s->arch));
            snprintf(s->weights_path, sizeof(s->weights_path), MD_FACET_DIR "/slot_%d.mdweights",
                     idx);
        }
    }
    fclose(f);
    c->count = md_facet_owned_count(c);
    if (c->invite_slot < 0 || c->invite_slot >= MD_FACET_MAX || !c->slots[c->invite_slot].occupied) {
        c->invite_slot = -1;
        for (int i = 0; i < MD_FACET_MAX; ++i) {
            if (c->slots[i].occupied) {
                c->invite_slot = i;
                break;
            }
        }
    }
    return true;
}
