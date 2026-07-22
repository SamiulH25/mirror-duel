#include "riftrun/riftrun.h"

#include "arena/arena_def.h"
#include "audio/audio.h"
#include "core/fsutil.h"
#include "core/profile.h"
#include "core/settings.h"
#include "fight/fight.h"
#include "fight/fight_loadout.h"
#include "loadout/loadout.h"
#include "loadout/loadout_riftrun.h"
#include "loadout/loadout_profile.h"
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

/* Blacksite mods — Corps stamp names; imprint mods speak bleed, never ML. */
static const MdMutationDef s_muts[] = {
    {MD_MUT_R_SMALL_RING, MD_MUT_KIND_RULE, "Containment", "Walkable radius ×0.82", false, false},
    {MD_MUT_R_TOUCH_RIM, MD_MUT_KIND_RULE, "Lip Law", "Outer band 0.75s = loss", false, false},
    {MD_MUT_R_NO_BLOCK, MD_MUT_KIND_RULE, "Open Hands", "Block ignored", false, false},
    {MD_MUT_R_SHARED_HP, MD_MUT_KIND_RULE, "Twin Vein", "One shared HP pool", false, false},
    {MD_MUT_R_SUDDEN, MD_MUT_KIND_RULE, "Contact Clock", "After 30s, next hit ends it", false, false},
    {MD_MUT_R_SHORT_TIMER, MD_MUT_KIND_RULE, "Fuse", "Round timer 45s", false, false},
    {MD_MUT_R_LOW_HP, MD_MUT_KIND_RULE, "Glass", "Start at 70% HP", false, false},
    {MD_MUT_R_NO_DASH, MD_MUT_KIND_RULE, "Rooted", "Dash disabled", false, false},
    {MD_MUT_K_ASYM, MD_MUT_KIND_KIT, "Split Arms", "Forced asymmetric kits", false, false},
    {MD_MUT_K_SWAP, MD_MUT_KIND_KIT, "Mirror Trade", "Swap weapons mid-match once", false, false},
    {MD_MUT_K_HEAVY_ONLY, MD_MUT_KIND_KIT, "Heavy Law", "Lights deal 0", false, false},
    {MD_MUT_K_LIGHT_ONLY, MD_MUT_KIND_KIT, "Needle Law", "Heavy/finisher disabled", false, false},
    {MD_MUT_K_LOCK_PIT, MD_MUT_KIND_KIT, "Claimed Floor", "Next 2 nodes locked pit", false, false},
    {MD_MUT_K_RIVAL_PICK, MD_MUT_KIND_KIT, "Mercury Choice", "Contact counters your arm", false, false},
    {MD_MUT_V_LEARN_2X, MD_MUT_KIND_RIVAL, "Echo Flood", "Next contact: imprint bleed runs hot", true,
     false},
    {MD_MUT_V_LEARN_0, MD_MUT_KIND_RIVAL, "Silence", "Next contact: imprint channel sealed", true,
     false},
    {MD_MUT_V_STEAL_DEMO, MD_MUT_KIND_RIVAL, "Theft", "Next contact: steals your field tapes", true,
     false},
    {MD_MUT_V_RAGE, MD_MUT_KIND_RIVAL, "Awaken Spike", "Contact imprint trust +0.2", false, true},
    {MD_MUT_V_SCRIPT_LOCK, MD_MUT_KIND_RIVAL, "Muscle Memory", "Next: drills only — no bleed", true,
     false},
    /* Legacy boons — migrated to Systems on pick; kept for old saves / pool gate. */
    {MD_MUT_B_HEAL, MD_MUT_KIND_BOON, "Reform Pack", "Soft mend between nodes", false, false},
    {MD_MUT_B_DASH_CD, MD_MUT_KIND_BOON, "Boost Coil", "Your dash CD ×0.7", false, false},
    {MD_MUT_B_METER, MD_MUT_KIND_BOON, "Heat Sink", "Start fights at 40% meter", false, false},
    {MD_MUT_B_SCOUT, MD_MUT_KIND_BOON, "Radar Sweep", "See next pit + contact arm", false, false},
    {MD_MUT_R_OPEN_FAULT, MD_MUT_KIND_RULE, "Open Fault", "Void span — bridges/wells; fall = loss", false,
     false},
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
    rr->hardpoint[MD_HP_LEFT] = MD_WEAPON_EMBER_BLADES;
    rr->hardpoint[MD_HP_RIGHT] = MD_WEAPON_MERCURY_SHIELD;
    rr->active_hardpoint = MD_HP_LEFT;
    rr->frame = MD_FRAME_MID;
    rr->systems_mask = MD_SYS_NONE;
    rr->draft_kind = MD_DRAFT_MUTATION;
    rr->pit_lock_id = (int)MD_ARENA_CLASSIC;
    snprintf(rr->contact_callsign, sizeof(rr->contact_callsign), "R-7/RIM");
    md_loadout_default(&rr->mech_loadout);
    md_loadout_sync_riftrun_legacy(rr);
    rr->salvage_count = 0;
    rr->awaiting_blueprint_file = false;
    rr->blueprint_pick_cursor = 0;
    memset(rr->part_offers, 0, sizeof(rr->part_offers));
}

const char *md_riftrun_node_label(int node)
{
    if (node >= MD_RIFTRUN_NODES) {
        return "Prime Draft";
    }
    if (node >= 8) {
        return "Draft Tease";
    }
    if (node >= 7) {
        return "Converge";
    }
    if (node >= 4) {
        return "Deep Contact";
    }
    if (node >= 1) {
        return "Sortie Contact";
    }
    return "Contact";
}

/* RF4 Acts I–III (+ Prime as act 4). Nodes: 1–3 / 4–6 / 7–8 / 9. */
int md_riftrun_act_for_node(int node)
{
    if (node >= MD_RIFTRUN_NODES) {
        return 4;
    }
    if (node >= 7) {
        return 3;
    }
    if (node >= 4) {
        return 2;
    }
    return 1;
}

float md_riftrun_copy_fidelity(int node)
{
    /* Cold-copy readability ramp — no spoiler dump; Prime max for RF5 polish. */
    switch (md_riftrun_act_for_node(node)) {
    case 4:
        return 1.00f;
    case 3:
        return node >= 8 ? 0.88f : 0.78f;
    case 2:
        return 0.42f + 0.08f * (float)(node - 4);
    default:
        return 0.12f + 0.08f * (float)(node > 0 ? node - 1 : 0);
    }
}

const char *md_riftrun_frame_name(MdFrameClass frame)
{
    switch (frame) {
    case MD_FRAME_LIGHT:
        return "Light";
    case MD_FRAME_HEAVY:
        return "Heavy";
    default:
        return "Mid";
    }
}

bool md_riftrun_has_system(const MdRiftRunState *rr, int flag)
{
    return rr != NULL && (rr->systems_mask & flag) != 0;
}

const char *md_riftrun_mut_kind_label(MdMutKind kind)
{
    switch (kind) {
    case MD_MUT_KIND_KIT:
        return "KIT";
    case MD_MUT_KIND_RIVAL:
        return "IMPRINT";
    case MD_MUT_KIND_BOON:
        return "SYSTEMS";
    default:
        return "LAW";
    }
}

const char *md_riftrun_hangar_name(MdHangarOfferId id)
{
    switch (id) {
    case MD_HANGAR_FRAME_LIGHT:
        return "Frame · Light";
    case MD_HANGAR_FRAME_MID:
        return "Frame · Mid";
    case MD_HANGAR_FRAME_HEAVY:
        return "Frame · Heavy";
    case MD_HANGAR_ARM_BOW:
        return "Arm · Cinder Bow";
    case MD_HANGAR_ARM_GLAIVE:
        return "Arm · Rift Glaive";
    case MD_HANGAR_ARM_SHIELD:
        return "Arm · Mercury Shield";
    case MD_HANGAR_ARM_BLADES:
        return "Arm · Ember Blades";
    case MD_HANGAR_SYS_BOOST:
        return "Sys · Boost Coil";
    case MD_HANGAR_SYS_HEAT:
        return "Sys · Heat Sink";
    case MD_HANGAR_SYS_REFORM:
        return "Sys · Reform Pack";
    case MD_HANGAR_SYS_RADAR:
        return "Sys · Radar Sweep";
    default:
        return "—";
    }
}

const char *md_riftrun_hangar_blurb(MdHangarOfferId id)
{
    switch (id) {
    case MD_HANGAR_FRAME_LIGHT:
        return "Faster stride. Thinner plating.";
    case MD_HANGAR_FRAME_MID:
        return "Balanced chassis. Corps standard.";
    case MD_HANGAR_FRAME_HEAVY:
        return "Heavier chassis. Slower legs.";
    case MD_HANGAR_ARM_BOW:
        return "Bolt Bow onto RIGHT hardpoint.";
    case MD_HANGAR_ARM_GLAIVE:
        return "Bolt Glaive onto RIGHT hardpoint.";
    case MD_HANGAR_ARM_SHIELD:
        return "Bolt Shield onto RIGHT hardpoint.";
    case MD_HANGAR_ARM_BLADES:
        return "Bolt Blades onto LEFT hardpoint.";
    case MD_HANGAR_SYS_BOOST:
        return "Dash cools faster. Corps issue.";
    case MD_HANGAR_SYS_HEAT:
        return "Start contacts at 40% meter.";
    case MD_HANGAR_SYS_REFORM:
        return "Soft mend between Field Strips.";
    case MD_HANGAR_SYS_RADAR:
        return "Stamp shows next pit + contact arm.";
    default:
        return "";
    }
}

const char *md_riftrun_hangar_slot_label(MdHangarOfferId id)
{
    if (id == MD_HANGAR_FRAME_LIGHT || id == MD_HANGAR_FRAME_MID || id == MD_HANGAR_FRAME_HEAVY) {
        return "FRAME";
    }
    if (id == MD_HANGAR_SYS_BOOST || id == MD_HANGAR_SYS_HEAT || id == MD_HANGAR_SYS_REFORM ||
        id == MD_HANGAR_SYS_RADAR) {
        return "SYSTEMS";
    }
    if (id != MD_HANGAR_NONE) {
        return "HARDPOINT";
    }
    return "—";
}

/* After clearing node N (<9): Field Strip on odd clears, Bay Blacksite on even. */
static bool md_riftrun_cleared_opens_hangar(int cleared_node)
{
    return cleared_node == 1 || cleared_node == 3 || cleared_node == 5 || cleared_node == 7;
}

static void md_riftrun_write_mech(FILE *f, const MdMechLoadout *loadout, bool canonical)
{
    if (f == NULL || loadout == NULL) {
        return;
    }
    fprintf(f, "mech_v 1\n");
    fprintf(f, "mech_canonical %d\n", canonical ? 1 : 0);
    fprintf(f, "mech_active %d\n", loadout->active_hardpoint);
    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        fprintf(f, "mech_part %d %u\n", i, loadout->slot[i]);
    }
}

static bool md_riftrun_read_mech_line(MdMechLoadout *loadout, bool *canonical, const char *line)
{
    if (loadout == NULL || line == NULL) {
        return false;
    }
    int slot = 0;
    unsigned int part = 0;
    if (strncmp(line, "mech_canonical ", 15) == 0) {
        int flag = 0;
        if (sscanf(line + 15, "%d", &flag) == 1 && canonical != NULL) {
            *canonical = flag != 0;
        }
        return true;
    }
    if (strncmp(line, "mech_active ", 12) == 0) {
        int active = 0;
        if (sscanf(line + 12, "%d", &active) == 1) {
            loadout->active_hardpoint = active;
        }
        return true;
    }
    if (strncmp(line, "mech_part ", 10) == 0 &&
        sscanf(line + 10, "%d %u", &slot, &part) == 2 && slot >= 0 &&
        slot < MD_PART_SLOT_COUNT) {
        loadout->slot[slot] = part;
        return true;
    }
    return false;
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
        } else if (strncmp(line, "loadout ", 8) == 0) {
            int lo = 0;
            sscanf(line + 8, "%d", &lo);
            cur->loadout_filed = lo != 0;
        } else if (strncmp(line, "frame ", 6) == 0) {
            sscanf(line + 6, "%d", &cur->frame);
        } else if (strncmp(line, "hp_l ", 5) == 0) {
            sscanf(line + 5, "%d", &cur->hardpoint_l);
        } else if (strncmp(line, "hp_r ", 5) == 0) {
            sscanf(line + 5, "%d", &cur->hardpoint_r);
        } else if (strncmp(line, "active_hp ", 10) == 0) {
            sscanf(line + 10, "%d", &cur->active_hardpoint);
        } else if (strncmp(line, "systems ", 8) == 0) {
            sscanf(line + 8, "%d", &cur->systems_mask);
        } else if (strncmp(line, "mech_", 5) == 0) {
            bool tmp = false;
            md_riftrun_read_mech_line(&cur->mech_loadout, &tmp, line);
            if (strncmp(line, "mech_canonical ", 15) == 0) {
                int flag = 0;
                if (sscanf(line + 15, "%d", &flag) == 1) {
                    cur->mech_canonical = flag != 0;
                }
            }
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
    for (int i = 0; i < MD_RIFTRUN_GHOST_MAX; ++i) {
        MdRiftGhost *g = &s_ghosts[i];
        if (!g->occupied) {
            continue;
        }
        if (!g->mech_canonical) {
            md_loadout_from_legacy(g->frame, g->hardpoint_l, g->hardpoint_r, g->active_hardpoint,
                                   g->systems_mask, &g->mech_loadout);
            g->mech_canonical = true;
        }
    }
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
        fprintf(f, "loadout %d\n", g->loadout_filed ? 1 : 0);
        fprintf(f, "frame %d\n", g->frame);
        fprintf(f, "hp_l %d\n", g->hardpoint_l);
        fprintf(f, "hp_r %d\n", g->hardpoint_r);
        fprintf(f, "active_hp %d\n", g->active_hardpoint);
        fprintf(f, "systems %d\n", g->systems_mask);
        md_riftrun_write_mech(f, &g->mech_loadout, g->mech_canonical);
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
    /* RF0: Descent is the product spine — always open on Bay 7. */
    (void)profile;
    return true;
}

/* Split Load: complementary dual-arm pairings for Descent (not rival counters). */
static MdWeaponId md_riftrun_split_pair(MdWeaponId primary)
{
    switch (primary) {
    case MD_WEAPON_EMBER_BLADES:
        return MD_WEAPON_MERCURY_SHIELD;
    case MD_WEAPON_MERCURY_SHIELD:
        return MD_WEAPON_EMBER_BLADES;
    case MD_WEAPON_CINDER_BOW:
        return MD_WEAPON_RIFT_GLAIVE;
    case MD_WEAPON_RIFT_GLAIVE:
        return MD_WEAPON_CINDER_BOW;
    default:
        return MD_WEAPON_MERCURY_SHIELD;
    }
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

/* Act I: random wrong kit (distinct contact). Never matches player active. */
static MdWeaponId md_riftrun_roll_wrong_kit(MdWeaponId player, uint32_t seed, int node)
{
    MdWeaponId pick = (MdWeaponId)((seed ^ (uint32_t)(node * 2654435761u)) % (uint32_t)MD_WEAPON_COUNT);
    if (pick == player) {
        pick = (MdWeaponId)(((int)pick + 1 + (node & 1)) % MD_WEAPON_COUNT);
    }
    if (pick == player) {
        pick = md_riftrun_counter_weapon(player);
    }
    return pick;
}

static const char *md_riftrun_habit_verb(MdWeaponId w)
{
    switch (w) {
    case MD_WEAPON_EMBER_BLADES:
        return "RUSH";
    case MD_WEAPON_CINDER_BOW:
        return "BOW";
    case MD_WEAPON_MERCURY_SHIELD:
        return "ANCHOR";
    case MD_WEAPON_RIFT_GLAIVE:
        return "REACH";
    default:
        return "ECHO";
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

/* RF8: seasonality — rotate a few banned LAW/KIT mods by clears%3 so Bay drafts vary. */
static bool md_riftrun_season_banned(const MdRiftRunState *rr, MdMutationId id)
{
    int season = (rr != NULL && rr->clears > 0) ? (rr->clears % 3) : 0;
    switch (season) {
    case 0:
        return id == MD_MUT_R_NO_DASH || id == MD_MUT_K_LOCK_PIT;
    case 1:
        return id == MD_MUT_R_SHARED_HP || id == MD_MUT_K_SWAP;
    default:
        return id == MD_MUT_R_TOUCH_RIM || id == MD_MUT_K_RIVAL_PICK;
    }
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
        if (md_riftrun_season_banned(rr, d->id)) {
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
        /* Season bans emptied the bag — retry without season filter. */
        for (size_t i = 0; i < sizeof(s_muts) / sizeof(s_muts[0]); ++i) {
            const MdMutationDef *d = &s_muts[i];
            if (d->kind != kind) {
                continue;
            }
            if (md_riftrun_owned_nonstack(rr, d->id)) {
                continue;
            }
            bag[n++] = d->id;
            if (n >= 32) {
                break;
            }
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

static bool md_riftrun_part_in_loadout(const MdMechLoadout *lo, MdPartId id)
{
    if (lo == NULL) {
        return false;
    }
    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        if (lo->slot[i] == id) {
            return true;
        }
    }
    return false;
}

static bool md_riftrun_offer_valid(const MdRiftRunState *rr, MdPartSlot slot, MdPartId part_id,
                                   char *reason, int reason_cap)
{
    if (rr == NULL || !md_part_id_valid(part_id)) {
        if (reason != NULL && reason_cap > 0) {
            snprintf(reason, (size_t)reason_cap, "unknown part");
        }
        return false;
    }
    const MdPartDef *def = md_part_def(part_id);
    if (def == NULL || def->slot != slot) {
        if (reason != NULL && reason_cap > 0) {
            snprintf(reason, (size_t)reason_cap, "wrong slot");
        }
        return false;
    }
    if (rr->mech_loadout.slot[slot] == part_id) {
        if (reason != NULL && reason_cap > 0) {
            snprintf(reason, (size_t)reason_cap, "already equipped");
        }
        return false;
    }
    if (md_riftrun_part_in_loadout(&rr->mech_loadout, part_id)) {
        if (reason != NULL && reason_cap > 0) {
            snprintf(reason, (size_t)reason_cap, "duplicate mount");
        }
        return false;
    }
    MdMechLoadout trial = rr->mech_loadout;
    trial.slot[slot] = part_id;
    char vreason[96];
    MdLoadoutStatus st = md_loadout_validate(&trial, vreason, (int)sizeof(vreason));
    if (st != MD_LOADOUT_OK) {
        if (reason != NULL && reason_cap > 0) {
            snprintf(reason, (size_t)reason_cap, "%.64s", vreason);
        }
        return false;
    }
    return true;
}

static void md_riftrun_track_salvage(MdRiftRunState *rr, MdPartId part_id, const MdProfile *profile)
{
    if (rr == NULL || md_profile_owns_part(profile, part_id)) {
        return;
    }
    for (int i = 0; i < rr->salvage_count; ++i) {
        if (rr->salvage_ids[i] == part_id) {
            return;
        }
    }
    if (rr->salvage_count >= MD_RIFTRUN_SALVAGE_MAX) {
        return;
    }
    rr->salvage_ids[rr->salvage_count++] = part_id;
}

static void md_riftrun_clear_salvage(MdRiftRunState *rr)
{
    if (rr == NULL) {
        return;
    }
    rr->salvage_count = 0;
    memset(rr->salvage_ids, 0, sizeof(rr->salvage_ids));
}

static MdPartSlot md_riftrun_field_strip_slots[MD_RIFTRUN_OFFER_COUNT] = {
    MD_PART_SLOT_CORE,
    MD_PART_SLOT_LEGS,
    MD_PART_SLOT_ARMS,
};

void md_riftrun_generate_hangar_offers(MdRiftRunState *rr)
{
    if (rr == NULL) {
        return;
    }
    s_rng = rr->seed ^ (uint32_t)(rr->node * 2654435761u) ^ 0xF1E1D1C1u;
    rr->draft_kind = MD_DRAFT_HANGAR;
    rr->offers[0] = rr->offers[1] = rr->offers[2] = MD_MUT_NONE;
    rr->hangar_offers[0] = rr->hangar_offers[1] = rr->hangar_offers[2] = MD_HANGAR_NONE;
    rr->draft_cursor = 0;

    int act = md_riftrun_act_for_node(rr->node);
    MdPartSlot slots[MD_PART_SLOT_COUNT];
    int slot_n = 0;
    slots[slot_n++] = MD_PART_SLOT_CORE;
    slots[slot_n++] = MD_PART_SLOT_LEGS;
    slots[slot_n++] = MD_PART_SLOT_ARMS;
    if (act >= 2) {
        slots[slot_n++] = MD_PART_SLOT_GENERATOR;
        slots[slot_n++] = MD_PART_SLOT_FCS;
        slots[slot_n++] = MD_PART_SLOT_SUPPORT;
    }
    if (act >= 3) {
        slots[slot_n++] = MD_PART_SLOT_BOOSTER;
        slots[slot_n++] = MD_PART_SLOT_WEAPON_LEFT;
        slots[slot_n++] = MD_PART_SLOT_WEAPON_RIGHT;
    }

    for (int offer_i = 0; offer_i < MD_RIFTRUN_OFFER_COUNT; ++offer_i) {
        MdPartSlot slot = slots[md_riftrun_rng_int(0, slot_n)];
        md_riftrun_field_strip_slots[offer_i] = slot;
        rr->part_offers[offer_i].slot = slot;
        rr->part_offers[offer_i].part_id = MD_PART_INVALID;
        rr->part_offers[offer_i].valid = false;
        rr->part_offers[offer_i].invalid_reason[0] = '\0';

        MdPartId candidates[32];
        int cand_n = 0;
        int cat = md_part_catalog_count();
        for (int ci = 0; ci < cat && cand_n < 32; ++ci) {
            MdPartId pid = md_part_catalog_id(ci);
            const MdPartDef *def = md_part_def(pid);
            if (def == NULL || def->slot != slot) {
                continue;
            }
            if (md_part_unlock_act(pid) > act) {
                continue;
            }
            if (!md_riftrun_offer_valid(rr, slot, pid, NULL, 0)) {
                continue;
            }
            candidates[cand_n++] = pid;
        }

        if (cand_n <= 0) {
            snprintf(rr->part_offers[offer_i].invalid_reason,
                     sizeof(rr->part_offers[offer_i].invalid_reason), "no compatible offer");
            continue;
        }

        /* Prefer parts not currently equipped; weight unowned higher on later acts. */
        MdPartId pick = candidates[md_riftrun_rng_int(0, cand_n)];
        for (int attempt = 0; attempt < 8; ++attempt) {
            MdPartId trial = candidates[md_riftrun_rng_int(0, cand_n)];
            if (trial != rr->mech_loadout.slot[slot]) {
                pick = trial;
                break;
            }
        }

        rr->part_offers[offer_i].part_id = pick;
        rr->part_offers[offer_i].valid =
            md_riftrun_offer_valid(rr, slot, pick, rr->part_offers[offer_i].invalid_reason,
                                   (int)sizeof(rr->part_offers[offer_i].invalid_reason));
    }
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
        w_rival = 0.20f;
        w_boon = 0.0f; /* Systems live on Field Strip now */
    } else if (rr->node <= 5) {
        w_rule = 0.35f;
        w_kit = 0.30f;
        w_rival = 0.35f;
        w_boon = 0.0f;
    } else {
        w_rule = 0.25f;
        w_kit = 0.30f;
        w_rival = 0.45f;
        w_boon = 0.0f;
    }
    (void)w_boon;

    bool need_pressure = md_riftrun_rule_count(rr) < 2;
    /* Mid/late Bay drafts push imprint pressure (nodes 5 and 8). */
    bool boss_draft = (rr->node == 5 || rr->node == 8);

    rr->draft_kind = MD_DRAFT_MUTATION;

    for (int slot = 0; slot < MD_RIFTRUN_OFFER_COUNT; ++slot) {
        MdMutKind kind;
        if (slot == 0 && need_pressure) {
            kind = (md_riftrun_rng_f() < 0.65f) ? MD_MUT_KIND_RULE : MD_MUT_KIND_KIT;
        } else if (boss_draft && slot == 1) {
            kind = MD_MUT_KIND_RIVAL;
        } else {
            float r = md_riftrun_rng_f();
            float sum = w_rule + w_kit + w_rival;
            float x = r * sum;
            if (x < w_rule) {
                kind = MD_MUT_KIND_RULE;
            } else if (x < w_rule + w_kit) {
                kind = MD_MUT_KIND_KIT;
            } else {
                kind = MD_MUT_KIND_RIVAL;
            }
        }

        MdMutationId pick = MD_MUT_NONE;
        for (int attempt = 0; attempt < 12; ++attempt) {
            pick = md_riftrun_pick_from_kind(rr, kind, need_pressure && slot == 0 &&
                                                           kind == MD_MUT_KIND_KIT);
            if (pick == MD_MUT_NONE) {
                /* fallback any non-boon kind */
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
            kind = (MdMutKind)((kind + 1) % 3); /* cycle RULE/KIT/RIVAL only */
        }
        rr->offers[slot] = pick;
    }

    /* Guarantee one imprint mod on pressure Bay drafts */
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
    /* RF4: ghost title = sortie name (not pilot spoiler / callsign). */
    const char *noun = "Sortie";
    if (rr->hardpoint[MD_HP_LEFT] != rr->hardpoint[MD_HP_RIGHT]) {
        noun = "Split-Load";
    }
    if (md_riftrun_stack_has(rr, MD_MUT_R_TOUCH_RIM)) {
        noun = "Lip-Law";
    } else if (md_riftrun_stack_has(rr, MD_MUT_V_LEARN_0) ||
               md_riftrun_stack_has(rr, MD_MUT_V_SCRIPT_LOCK)) {
        noun = "Silence";
    } else if (md_riftrun_stack_has(rr, MD_MUT_V_LEARN_2X) ||
               md_riftrun_rage_stacks(rr) > 0) {
        noun = "Echo-Flood";
    } else if (md_riftrun_stack_has(rr, MD_MUT_R_NO_BLOCK)) {
        noun = "Open-Frame";
    } else if (md_riftrun_stack_has(rr, MD_MUT_R_LOW_HP)) {
        noun = "Glass";
    } else if (md_riftrun_stack_has(rr, MD_MUT_R_SHARED_HP)) {
        noun = "Twin-Vein";
    } else if (md_riftrun_stack_has(rr, MD_MUT_K_HEAVY_ONLY)) {
        noun = "Heavy-Mount";
    } else if (md_riftrun_stack_has(rr, MD_MUT_K_LIGHT_ONLY)) {
        noun = "Needle";
    } else if (rr->frame == MD_FRAME_HEAVY) {
        noun = "Heavy-Frame";
    } else if (rr->frame == MD_FRAME_LIGHT) {
        noun = "Light-Frame";
    }

    if (cleared) {
        snprintf(out, (size_t)cap, "%s Clear", noun);
    } else if (rr->nodes_won >= 6) {
        snprintf(out, (size_t)cap, "%s Scar", noun);
    } else {
        snprintf(out, (size_t)cap, "%s Sortie", noun);
    }
}

void md_riftrun_save_active(const MdRiftRunState *rr)
{
    if (rr == NULL || !rr->active) {
        return;
    }
    md_riftrun_ensure_dirs();
    /* RF8: atomic write — tmp then rename so crash mid-save doesn't truncate. */
    const char *tmp_path = "saves/riftrun/active.md.tmp";
    FILE *f = fopen(tmp_path, "w");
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
    fprintf(f, "hp_l %d\n", (int)rr->hardpoint[MD_HP_LEFT]);
    fprintf(f, "hp_r %d\n", (int)rr->hardpoint[MD_HP_RIGHT]);
    fprintf(f, "active_hp %d\n", rr->active_hardpoint);
    fprintf(f, "frame %d\n", (int)rr->frame);
    fprintf(f, "systems %d\n", rr->systems_mask);
    md_riftrun_write_mech(f, &rr->mech_loadout, rr->mech_canonical);
    fprintf(f, "salvage_count %d\n", rr->salvage_count);
    for (int i = 0; i < rr->salvage_count; ++i) {
        fprintf(f, "salvage %u\n", rr->salvage_ids[i]);
    }
    for (int i = 0; i < MD_RIFTRUN_OFFER_COUNT; ++i) {
        const MdPartOffer *po = &rr->part_offers[i];
        fprintf(f, "part_offer %d %d %u %d\n", i, (int)po->slot, po->part_id, po->valid ? 1 : 0);
    }
    fprintf(f, "hangar_done %d\n", rr->hangar_draft_done ? 1 : 0);
    fprintf(f, "pattern_w %d\n", rr->pattern_whisper_fired ? 1 : 0);
    fprintf(f, "finale_w %d\n", rr->finale_whisper_fired ? 1 : 0);
    fprintf(f, "draft_kind %d\n", (int)rr->draft_kind);
    fprintf(f, "pit_lock_rem %d\n", rr->pit_lock_remaining);
    fprintf(f, "pit_lock_id %d\n", rr->pit_lock_id);
    fprintf(f, "awaiting_draft %d\n", rr->awaiting_draft ? 1 : 0);
    fprintf(f, "awaiting_blueprint %d\n", rr->awaiting_blueprint_file ? 1 : 0);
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
    if (fclose(f) != 0) {
        remove(tmp_path);
        return;
    }
    remove(MD_RIFTRUN_ACTIVE);
    if (rename(tmp_path, MD_RIFTRUN_ACTIVE) != 0) {
        /* Fallback: copy failed rename leaves tmp; try direct open path. */
        rename(tmp_path, MD_RIFTRUN_ACTIVE);
    }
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
    {
        int hl = pw, hr = pw, ah = 0, fr = 0, hd = 0, pwisp = 0, dk = 0, sys = 0;
        /* Optional RF1+ fields — older saves omit them; keep defaults from init. */
        long pos = ftell(f);
        if (fscanf(f, "hp_l %d\n", &hl) == 1) {
            fscanf(f, "hp_r %d\n", &hr);
            fscanf(f, "active_hp %d\n", &ah);
            fscanf(f, "frame %d\n", &fr);
            pos = ftell(f);
            if (fscanf(f, "systems %d\n", &sys) != 1) {
                fseek(f, pos, SEEK_SET);
                sys = 0;
            }
            {
                long after_sys = ftell(f);
                int mech_ver = 0;
                bool mech_loaded = false;
                if (fscanf(f, "mech_v %d\n", &mech_ver) == 1 && mech_ver >= 1) {
                    char line[128];
                    while (fgets(line, sizeof(line), f) != NULL) {
                        if (strncmp(line, "hangar_done ", 12) == 0) {
                            sscanf(line + 12, "%d", &hd);
                            break;
                        }
                        if (strncmp(line, "salvage_count ", 14) == 0) {
                            int sc = 0;
                            sscanf(line + 14, "%d", &sc);
                            rr->salvage_count = 0;
                            (void)sc;
                            continue;
                        }
                        if (strncmp(line, "salvage ", 8) == 0) {
                            unsigned int sid = 0;
                            if (sscanf(line + 8, "%u", &sid) == 1 &&
                                rr->salvage_count < MD_RIFTRUN_SALVAGE_MAX) {
                                rr->salvage_ids[rr->salvage_count++] = sid;
                            }
                            continue;
                        }
                        if (strncmp(line, "part_offer ", 11) == 0) {
                            int offer_i = 0;
                            int slot = 0;
                            unsigned int pid = 0;
                            int valid = 0;
                            if (sscanf(line + 11, "%d %d %u %d", &offer_i, &slot, &pid, &valid) ==
                                    4 &&
                                offer_i >= 0 && offer_i < MD_RIFTRUN_OFFER_COUNT) {
                                rr->part_offers[offer_i].slot = (MdPartSlot)slot;
                                rr->part_offers[offer_i].part_id = pid;
                                rr->part_offers[offer_i].valid = valid != 0;
                            }
                            continue;
                        }
                        md_riftrun_read_mech_line(&rr->mech_loadout, &rr->mech_canonical, line);
                    }
                    mech_loaded = true;
                } else {
                    fseek(f, after_sys, SEEK_SET);
                    fscanf(f, "hangar_done %d\n", &hd);
                }
                if (!mech_loaded) {
                    rr->mech_canonical = false;
                }
            }
            fscanf(f, "pattern_w %d\n", &pwisp);
            {
                int fw = 0;
                long fpos = ftell(f);
                if (fscanf(f, "finale_w %d\n", &fw) == 1) {
                    rr->finale_whisper_fired = fw != 0;
                } else {
                    fseek(f, fpos, SEEK_SET);
                    rr->finale_whisper_fired = false;
                }
            }
            fscanf(f, "draft_kind %d\n", &dk);
            rr->hardpoint[MD_HP_LEFT] = (MdWeaponId)hl;
            rr->hardpoint[MD_HP_RIGHT] = (MdWeaponId)hr;
            rr->active_hardpoint = ah;
            rr->frame = (MdFrameClass)fr;
            rr->systems_mask = sys;
            rr->hangar_draft_done = hd != 0;
            rr->pattern_whisper_fired = pwisp != 0;
            rr->draft_kind = (MdRiftDraftKind)dk;
        } else {
            fseek(f, pos, SEEK_SET);
            rr->hardpoint[MD_HP_LEFT] = (MdWeaponId)pw;
            rr->hardpoint[MD_HP_RIGHT] = md_riftrun_split_pair((MdWeaponId)pw);
            rr->active_hardpoint = MD_HP_LEFT;
        }
    }
    fscanf(f, "pit_lock_rem %d\n", &rr->pit_lock_remaining);
    fscanf(f, "pit_lock_id %d\n", &rr->pit_lock_id);
    fscanf(f, "awaiting_draft %d\n", &ad);
    {
        int abp = 0;
        long pos = ftell(f);
        if (fscanf(f, "awaiting_blueprint %d\n", &abp) == 1) {
            rr->awaiting_blueprint_file = abp != 0;
        } else {
            fseek(f, pos, SEEK_SET);
            rr->awaiting_blueprint_file = false;
        }
    }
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
    /* Migrate legacy boons on stack → Systems mask. */
    {
        int w = 0;
        for (int i = 0; i < rr->stack_count; ++i) {
            MdMutationId id = rr->stack[i];
            if (id == MD_MUT_B_DASH_CD) {
                rr->systems_mask |= MD_SYS_BOOST;
                continue;
            }
            if (id == MD_MUT_B_METER) {
                rr->systems_mask |= MD_SYS_HEAT_SINK;
                continue;
            }
            if (id == MD_MUT_B_HEAL) {
                rr->systems_mask |= MD_SYS_REFORM;
                continue;
            }
            if (id == MD_MUT_B_SCOUT) {
                rr->systems_mask |= MD_SYS_RADAR;
                continue;
            }
            rr->stack[w++] = id;
        }
        rr->stack_count = w;
    }
    /* RF8 crash-resume harden — clamp corrupt / partial fields before accept. */
    if (rr->node < 1 || rr->node > MD_RIFTRUN_NODES) {
        return false;
    }
    if ((int)rr->player_weapon < 0 || (int)rr->player_weapon >= (int)MD_WEAPON_COUNT) {
        rr->player_weapon = MD_WEAPON_EMBER_BLADES;
    }
    rr->player_weapon = md_weapon_clamp(rr->player_weapon);
    if ((int)rr->rival_weapon < 0 || (int)rr->rival_weapon >= (int)MD_WEAPON_COUNT) {
        rr->rival_weapon = rr->player_weapon;
    }
    rr->rival_weapon = md_weapon_clamp(rr->rival_weapon);
    if ((int)rr->hardpoint[MD_HP_LEFT] < 0 ||
        (int)rr->hardpoint[MD_HP_LEFT] >= (int)MD_WEAPON_COUNT) {
        rr->hardpoint[MD_HP_LEFT] = rr->player_weapon;
    }
    if ((int)rr->hardpoint[MD_HP_RIGHT] < 0 ||
        (int)rr->hardpoint[MD_HP_RIGHT] >= (int)MD_WEAPON_COUNT) {
        rr->hardpoint[MD_HP_RIGHT] = md_riftrun_split_pair(rr->hardpoint[MD_HP_LEFT]);
    }
    if (rr->active_hardpoint < 0 || rr->active_hardpoint >= MD_HP_COUNT) {
        rr->active_hardpoint = MD_HP_LEFT;
    }
    if (rr->frame < MD_FRAME_LIGHT || rr->frame >= MD_FRAME_CLASS_COUNT) {
        rr->frame = MD_FRAME_MID;
    }
    if (rr->nodes_won < 0) {
        rr->nodes_won = 0;
    }
    if (rr->nodes_won > MD_RIFTRUN_NODES) {
        rr->nodes_won = MD_RIFTRUN_NODES;
    }
    if (rr->heal_bank < 0.0f) {
        rr->heal_bank = 0.0f;
    }
    md_loadout_clamp(&rr->mech_loadout);
    if (rr->mech_canonical) {
        md_loadout_sync_riftrun_legacy(rr);
    } else {
        md_loadout_sync_riftrun_from_mech(rr);
        rr->mech_canonical = true;
    }
    return true;
}

static int md_riftrun_roll_arena(MdRiftRunState *rr, bool want_void)
{
    if (rr->pit_lock_remaining > 0) {
        return rr->pit_lock_id;
    }

    /* Solid bay floors by default — void only when Open Fault challenges. */
    static const int k_solid[] = {(int)MD_ARENA_CLASSIC, (int)MD_ARENA_CAGE};
    static const int k_void[] = {(int)MD_ARENA_HOLLOW_CROWN, (int)MD_ARENA_SPIRE_WALK,
                                 (int)MD_ARENA_TWIN_MOATS, (int)MD_ARENA_SHARD_GARDEN};
    const int solid_n = (int)(sizeof(k_solid) / sizeof(k_solid[0]));
    const int void_n = (int)(sizeof(k_void) / sizeof(k_void[0]));

    int pick;
    if (want_void) {
        /* Prefer variety: avoid repeating last void if possible. */
        pick = k_void[md_riftrun_rng_int(0, void_n)];
        if (rr->pit_history_count > 0 && void_n > 1) {
            int last = rr->pit_history[rr->pit_history_count - 1];
            int guard = 0;
            while (pick == last && guard++ < 6) {
                pick = k_void[md_riftrun_rng_int(0, void_n)];
            }
        }
    } else {
        /* Node-tinted solid pick — still randomized, never void. */
        int node = rr->node;
        if (node == 9) {
            /* Prime: briefing chamber feel — Bay Pad preferred. */
            pick = (md_riftrun_rng_f() < 0.70f) ? (int)MD_ARENA_CLASSIC : (int)MD_ARENA_CAGE;
        } else if (node <= 3) {
            pick = k_solid[md_riftrun_rng_int(0, solid_n)];
        } else if (node <= 6) {
            pick = (md_riftrun_rng_f() < 0.45f) ? (int)MD_ARENA_CAGE : (int)MD_ARENA_CLASSIC;
        } else {
            pick = k_solid[md_riftrun_rng_int(0, solid_n)];
        }
        if (rr->pit_history_count > 0 && solid_n > 1 && md_riftrun_rng_f() < 0.55f) {
            int last = rr->pit_history[rr->pit_history_count - 1];
            if (last == (int)MD_ARENA_CLASSIC || last == (int)MD_ARENA_CAGE) {
                pick = (last == (int)MD_ARENA_CLASSIC) ? (int)MD_ARENA_CAGE : (int)MD_ARENA_CLASSIC;
            }
        }
    }
    return (int)md_arena_clamp_id(pick);
}

/* Per-node Corps challenge — randomized by act; seeds unique sortie pressure. */
static MdMutationId md_riftrun_roll_node_challenge(MdRiftRunState *rr)
{
    if (rr == NULL || rr->ghost_rematch) {
        return MD_MUT_NONE;
    }
    /* Node 1 = clean onboarding. Prime = equal-weight Bo3, no random law. */
    if (rr->node <= 1 || rr->node >= 9) {
        return MD_MUT_NONE;
    }

    int act = md_riftrun_act_for_node(rr->node);
    float chance = (act == 1) ? 0.60f : ((act == 2) ? 0.88f : 1.0f);
    if (md_riftrun_rng_f() > chance) {
        return MD_MUT_NONE;
    }

    static const MdMutationId k_act1[] = {
        MD_MUT_R_SMALL_RING, MD_MUT_R_LOW_HP, MD_MUT_R_SHORT_TIMER, MD_MUT_R_NO_DASH,
        MD_MUT_K_LIGHT_ONLY,
    };
    static const MdMutationId k_act2[] = {
        MD_MUT_R_NO_BLOCK,     MD_MUT_R_SHARED_HP, MD_MUT_R_SMALL_RING, MD_MUT_R_OPEN_FAULT,
        MD_MUT_K_HEAVY_ONLY,   MD_MUT_K_LIGHT_ONLY, MD_MUT_R_SUDDEN,    MD_MUT_R_NO_DASH,
        MD_MUT_R_LOW_HP,
    };
    static const MdMutationId k_act3[] = {
        MD_MUT_R_OPEN_FAULT, MD_MUT_R_SUDDEN,    MD_MUT_R_SHARED_HP, MD_MUT_R_NO_BLOCK,
        MD_MUT_K_HEAVY_ONLY, MD_MUT_R_OPEN_FAULT, MD_MUT_R_LOW_HP,   MD_MUT_R_SMALL_RING,
    };

    const MdMutationId *pool = k_act1;
    int n = (int)(sizeof(k_act1) / sizeof(k_act1[0]));
    if (act == 2) {
        pool = k_act2;
        n = (int)(sizeof(k_act2) / sizeof(k_act2[0]));
    } else if (act >= 3) {
        pool = k_act3;
        n = (int)(sizeof(k_act3) / sizeof(k_act3[0]));
    }
    return pool[md_riftrun_rng_int(0, n)];
}

static void md_riftrun_apply_rule_mut(MdFightState *fight, MdMutationId id)
{
    switch (id) {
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
    case MD_MUT_R_OPEN_FAULT:
        /* Arena pick handled separately via want_void. */
        break;
    default:
        break;
    }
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
    fight->rr_copy_fidelity = 0.0f;
    fight->rr_prime_equal = false;
    fight->rr_descent_node = 0;
    fight->rr_node_challenge = 0;
    fight->dogtag_flash = 0.0f;
    fight->hard_swap_enabled = false;
    fight->hardpoint[0] = MD_WEAPON_EMBER_BLADES;
    fight->hardpoint[1] = MD_WEAPON_EMBER_BLADES;
    fight->active_hardpoint = 0;
    fight->hard_swap_open = 0.0f;
    fight->hard_swap_open_max = MD_HARD_SWAP_OPEN_DUR;
    fight->hard_swap_cd = 0.0f;
    fight->hard_swap_pending = false;
    fight->rival_hardpoint[0] = MD_WEAPON_EMBER_BLADES;
    fight->rival_hardpoint[1] = MD_WEAPON_EMBER_BLADES;
    fight->rival_active_hardpoint = 0;
    fight->rival_hard_swap_open = 0.0f;
    fight->rival_hard_swap_cd = 0.0f;
    fight->rival_hard_swap_pending = false;
}

static void md_riftrun_push_stack(MdRiftRunState *rr, MdMutationId id)
{
    /* RF3: legacy boons migrate into Systems mask (Blacksite stays rule/kit/imprint). */
    switch (id) {
    case MD_MUT_B_DASH_CD:
        rr->systems_mask |= MD_SYS_BOOST;
        return;
    case MD_MUT_B_METER:
        rr->systems_mask |= MD_SYS_HEAT_SINK;
        return;
    case MD_MUT_B_HEAL:
        rr->systems_mask |= MD_SYS_REFORM;
        rr->heal_bank += 1.0f;
        return;
    case MD_MUT_B_SCOUT:
        rr->systems_mask |= MD_SYS_RADAR;
        return;
    default:
        break;
    }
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
        /* Lock solid Bay floors only — void is Open Fault territory. */
        rr->pit_lock_id = (md_riftrun_rng_f() < 0.5f) ? (int)MD_ARENA_CLASSIC : (int)MD_ARENA_CAGE;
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
    fight->hard_swap_enabled =
        rr->active && (!rr->ghost_rematch ||
                       (rr->hardpoint[MD_HP_LEFT] != rr->hardpoint[MD_HP_RIGHT]));
    fight->hardpoint[MD_HP_LEFT] = rr->hardpoint[MD_HP_LEFT];
    fight->hardpoint[MD_HP_RIGHT] = rr->hardpoint[MD_HP_RIGHT];
    fight->active_hardpoint = rr->active_hardpoint;
    fight->hard_swap_open = 0.0f;
    fight->hard_swap_open_max = MD_HARD_SWAP_OPEN_DUR;
    fight->hard_swap_cd = 0.0f;
    fight->hard_swap_pending = false;

    /* RF4 kit ladder: Act I wrong kits → Act II habit rhyme → Act III converge.
     * RF5 Prime: full run-build clone (frame / hardpoints / systems / stack stamps). */
    bool prime = !rr->ghost_rematch && rr->node >= MD_RIFTRUN_NODES;
    fight->rr_prime_equal = prime;
    fight->dogtag_flash = 0.0f;
    fight->rival_hardpoint[MD_HP_LEFT] = rr->hardpoint[MD_HP_LEFT];
    fight->rival_hardpoint[MD_HP_RIGHT] = rr->hardpoint[MD_HP_RIGHT];
    fight->rival_active_hardpoint = rr->active_hardpoint;
    fight->rival_hard_swap_open = 0.0f;
    fight->rival_hard_swap_cd = 0.0f;
    fight->rival_hard_swap_pending = false;
    if (prime) {
        /* Equal weight: identical Split Load + active arm — no kit inflation. */
        rr->rival_weapon = rr->hardpoint[rr->active_hardpoint];
        rr->rival_weapon_set = true;
        fight->rival_weapon = rr->rival_weapon;
        fight->selected_weapon = rr->hardpoint[rr->active_hardpoint];
        fight->asymmetric_weapons = false;
        fight->rival_hardpoint[MD_HP_LEFT] = rr->hardpoint[MD_HP_LEFT];
        fight->rival_hardpoint[MD_HP_RIGHT] = rr->hardpoint[MD_HP_RIGHT];
        fight->rival_active_hardpoint = rr->active_hardpoint;
    } else if (md_riftrun_stack_has(rr, MD_MUT_K_ASYM) ||
               md_riftrun_stack_has(rr, MD_MUT_K_RIVAL_PICK) || rr->rival_weapon_set) {
        fight->rival_weapon = rr->rival_weapon;
        fight->asymmetric_weapons = (rr->rival_weapon != rr->player_weapon) ||
                                    md_riftrun_stack_has(rr, MD_MUT_K_ASYM);
    } else if (!rr->ghost_rematch && md_riftrun_act_for_node(rr->node) == 1) {
        /* Act I contacts: randomized wrong kit. */
        fight->rival_weapon = md_riftrun_roll_wrong_kit(rr->player_weapon, rr->seed, rr->node);
        fight->asymmetric_weapons = (fight->rival_weapon != rr->player_weapon);
    } else if (!rr->ghost_rematch && md_riftrun_act_for_node(rr->node) == 2) {
        /* Act II: habit rhyme — off-hand / counter / rare active echo. */
        unsigned roll = (rr->seed ^ (uint32_t)(rr->node * 747796405u)) % 10u;
        if (roll < 5u) {
            int off = (rr->active_hardpoint == MD_HP_LEFT) ? MD_HP_RIGHT : MD_HP_LEFT;
            fight->rival_weapon = rr->hardpoint[off];
        } else if (roll < 8u) {
            fight->rival_weapon = md_riftrun_counter_weapon(rr->player_weapon);
        } else {
            fight->rival_weapon = rr->hardpoint[rr->active_hardpoint];
        }
        fight->asymmetric_weapons = (fight->rival_weapon != rr->player_weapon);
    } else if (!rr->ghost_rematch) {
        /* Act III converge toward active hardpoint. */
        fight->rival_weapon = rr->hardpoint[rr->active_hardpoint];
        fight->asymmetric_weapons = false;
    } else {
        fight->rival_weapon = rr->player_weapon;
        fight->asymmetric_weapons = false;
    }

    fight->rr_copy_fidelity =
        rr->ghost_rematch ? 0.72f : md_riftrun_copy_fidelity(rr->node);
    fight->rr_descent_node = rr->ghost_rematch ? 0 : rr->node;

    if (!rr->mech_canonical) {
        md_loadout_sync_riftrun_from_mech(rr);
    }
    md_fight_set_mech_loadout(fight, MD_FIGHTER_PLAYER, &rr->mech_loadout);
    if (prime || rr->ghost_rematch) {
        md_fight_set_mech_loadout(fight, MD_FIGHTER_RIVAL, &rr->mech_loadout);
    } else {
        MdMechLoadout rival_lo;
        md_fight_loadout_default_starter(fight->rival_weapon, &rival_lo);
        md_fight_set_mech_loadout(fight, MD_FIGHTER_RIVAL, &rival_lo);
    }

    /* Permanent Blacksite stack */
    for (int i = 0; i < rr->stack_count; ++i) {
        md_riftrun_apply_rule_mut(fight, rr->stack[i]);
    }

    /* RF3 Systems slot — heat/reform/radar use fight stamps.
     * Canonical modular loadouts encode Boost Coil dash economy in derived stats;
     * applying rr_dash_cd_mul again would double-stack (0.70 × 0.70). */
    if (md_riftrun_has_system(rr, MD_SYS_HEAT_SINK)) {
        fight->rr_meter_start = MD_FINISHER_METER_MAX * 0.40f;
    }
    if (!rr->mech_canonical && md_riftrun_has_system(rr, MD_SYS_BOOST)) {
        fight->rr_dash_cd_mul = 0.70f;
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
            md_riftrun_apply_rule_mut(fight, rr->next_only[i]);
            break;
        }
    }
    rr->next_only_count = 0;
    rr->steal_pending = steal;

    /* RF4 fidelity ladder by Act (Silence / Echo Flood still gate learn_mul).
     * Run-brain stays isolated (run_net only); Act I damps demos hard. */
    if (!rr->ghost_rematch) {
        float trust = 0.20f * (float)md_riftrun_rage_stacks(rr);
        int act = md_riftrun_act_for_node(rr->node);
        if (act >= 4) {
            /* RF5/RF8 Prime — high fidelity; Silence cannot mute; equal weight (no HP inflate).
             * Trust capped below aimbot — style copy of habits, not perfect track. */
            learn_mul = 2;
            md_rival_run_set_learn_mul(learn_mul);
            md_rival_run_set_script_only(false);
            md_rival_run_set_trust_bonus(0.34f + trust);
        } else if (act == 1) {
            /* Act I: damp + wrong kits — contacts feel like other pilots. */
            if (rr->node <= 2) {
                if (learn_mul != 2) {
                    learn_mul = 0; /* silence demos unless Echo Flood */
                }
            } else if (learn_mul != 0 && learn_mul != 2) {
                learn_mul = 1;
            }
            md_rival_run_set_learn_mul(learn_mul);
            md_rival_run_set_script_only(script_only || (rr->node == 1 && learn_mul == 0));
            md_rival_run_set_trust_bonus(0.02f * (float)(rr->node - 1) + trust * 0.35f);
        } else if (act == 2) {
            /* Act II: habit rhyme — imprint starts matching tells. */
            if (learn_mul != 0 && learn_mul != 2) {
                learn_mul = 1;
            }
            md_rival_run_set_learn_mul(learn_mul);
            md_rival_run_set_script_only(script_only);
            md_rival_run_set_trust_bonus(0.12f + 0.04f * (float)(rr->node - 4) + trust);
        } else {
            /* Act III: callsign / silhouette convergence pressure. */
            if (learn_mul != 0 && learn_mul != 2) {
                learn_mul = 1;
            }
            if (rr->node >= 8 && learn_mul == 1) {
                learn_mul = 2; /* Draft Tease runs hot */
            }
            md_rival_run_set_learn_mul(learn_mul);
            md_rival_run_set_script_only(script_only);
            md_rival_run_set_trust_bonus(0.24f + 0.05f * (float)(rr->node - 7) + trust);
        }
    }

    s_rng = rr->seed ^ (uint32_t)(rr->node * 747796405u);

    /* Roll a per-node challenge before pit pick (void needs Open Fault). */
    MdMutationId challenge = md_riftrun_roll_node_challenge(rr);
    fight->rr_node_challenge = (int)challenge;
    if (challenge != MD_MUT_NONE) {
        md_riftrun_apply_rule_mut(fight, challenge);
    }

    bool want_void = (challenge == MD_MUT_R_OPEN_FAULT) || md_riftrun_stack_has(rr, MD_MUT_R_OPEN_FAULT);
    /* Claimed Floor may lock a void pit — honor lock regardless. */
    int arena = md_riftrun_roll_arena(rr, want_void);
    fight->arena_id = arena;
    if (rr->pit_lock_remaining > 0) {
        rr->pit_lock_remaining -= 1;
    }
    if (rr->pit_history_count < MD_RIFTRUN_NODES) {
        rr->pit_history[rr->pit_history_count++] = arena;
    }

    /* Lip Law only makes sense on void / lethal floors — neutralize on solid Bay/Cage. */
    if (fight->rr_lip_law) {
        const MdArenaDef *adef = md_arena_get(md_arena_clamp_id(arena));
        bool voidish = adef != NULL && (adef->rim_lethal || adef->floor == MD_FLOOR_BRIDGES ||
                                        adef->floor == MD_FLOOR_DISK_HOLE);
        if (!voidish) {
            fight->rr_lip_law = false;
        }
    }

    /* Descent default: best-of-3 (first to 2). Contact Clock / Twin Vein force Bo1. */
    if (rr->ghost_rematch) {
        fight->rounds_to_win = md_settings_rounds_to_win(&game->settings);
    } else if (fight->rr_sudden || fight->rr_shared_hp) {
        fight->rounds_to_win = 1;
    } else {
        fight->rounds_to_win = 2;
    }

    game->last_arena_id = arena;
}

static void md_riftrun_assign_callsign(MdRiftRunState *rr)
{
    /* RF4 contact naming tables — Corps stamps early → habit verbs → B-07 converge. */
    static const char *k_act1[] = {"R-7/RIM", "MUD/ANCHOR", "LIFT/COLT", "DOCK/WELD", "SHAFT/NAIL"};
    const char *verb = md_riftrun_habit_verb(rr->player_weapon);
    int act = md_riftrun_act_for_node(rr->node);
    unsigned idx = (rr->seed ^ (uint32_t)(rr->node * 2654435761u)) % 5u;

    if (act >= 4) {
        snprintf(rr->contact_callsign, sizeof(rr->contact_callsign), "B-07/PRIME");
    } else if (act == 3) {
        /* Act III: callsign drifts toward player stamp. */
        if (rr->node >= 8) {
            snprintf(rr->contact_callsign, sizeof(rr->contact_callsign), "B-07/%s", verb);
        } else {
            snprintf(rr->contact_callsign, sizeof(rr->contact_callsign), "BRD-7/%s", verb);
        }
    } else if (act == 2) {
        /* Act II: same format, player's habit verbs appear. */
        static const char *k_pref[] = {"R-7", "MUD", "SHAFT", "DOCK", "LIFT"};
        unsigned p = (rr->seed ^ (uint32_t)(rr->node * 974811u)) % 5u;
        snprintf(rr->contact_callsign, sizeof(rr->contact_callsign), "%s/%s", k_pref[p], verb);
    } else {
        snprintf(rr->contact_callsign, sizeof(rr->contact_callsign), "%s", k_act1[idx % 5u]);
    }
}

static void md_riftrun_fire_node_whisper(MdGame *game)
{
    MdRiftRunState *rr = &game->riftrun;
    if (rr->ghost_rematch) {
        return;
    }
    int act = md_riftrun_act_for_node(rr->node);
    bool fired = false;
    if (rr->node == 1) {
        /* RF8 onboarding: first Descent Hard-Swap tip (then contact stamp). */
        if (!game->profile.whisper_hardswap_seen) {
            snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                     "Hard-Swap — Q / Y opens the frame. Vulnerable while stripping.");
            game->menu.whisper_timer = 4.2f;
            game->profile.whisper_hardswap_seen = true;
            md_profile_save(&game->profile);
        } else {
            snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                     "Sortie contact %s — weapons free.", rr->contact_callsign);
            game->menu.whisper_timer = 3.5f;
        }
        fired = true;
    } else if (act == 2 && rr->node == 4 && !rr->pattern_whisper_fired) {
        snprintf(game->menu.whisper, sizeof(game->menu.whisper), "Pattern match on your line.");
        game->menu.whisper_timer = 3.8f;
        rr->pattern_whisper_fired = true;
        fired = true;
    } else if (rr->node == 5) {
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "Imprint bleed. Not your radio.");
        game->menu.whisper_timer = 3.5f;
        fired = true;
    } else if (rr->node == 7) {
        snprintf(game->menu.whisper, sizeof(game->menu.whisper), "Callsign match. Disregard.");
        game->menu.whisper_timer = 3.5f;
        fired = true;
    } else if (rr->node == 8) {
        /* Pre-boss — Act III Draft Tease before Prime. */
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "Prime Draft inbound. Same weight.");
        game->menu.whisper_timer = 4.0f;
        fired = true;
    } else if (rr->node >= MD_RIFTRUN_NODES) {
        /* Finale chamber open — identity still withheld until clear. */
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "You taught it. It logged everything.");
        game->menu.whisper_timer = 4.2f;
        rr->finale_whisper_fired = true;
        fired = true;
    }
    if (fired) {
        md_audio_play(MD_SFX_RADIO);
    }

    /* Radar Sweep — Corps stamp peek (diegetic, not a shop). */
    if (md_riftrun_has_system(rr, MD_SYS_RADAR) && rr->node < MD_RIFTRUN_NODES &&
        game->menu.whisper_timer < 0.5f) {
        const char *pit = md_arena_name(md_arena_clamp_id(game->fight.arena_id));
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "Radar stamp: %s · contact arm filed.", pit);
        game->menu.whisper_timer = 3.0f;
    }
}

static void md_riftrun_start_node_fight(MdGame *game)
{
    MdRiftRunState *rr = &game->riftrun;
    md_riftrun_assign_callsign(rr);
    /* Sync active weapon from dual hardpoints before apply. */
    if (rr->active_hardpoint < 0 || rr->active_hardpoint >= MD_HP_COUNT) {
        rr->active_hardpoint = MD_HP_LEFT;
    }
    rr->player_weapon = rr->hardpoint[rr->active_hardpoint];

    md_riftrun_apply_to_fight(game);
    md_fight_reset_match(&game->fight);
    /* Stamps survive reset_match — do NOT re-apply (would wipe next_only, re-roll
     * arena/challenge, and double-decrement pit locks). */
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
        if (fight->rr_prime_equal) {
            /* Equal Systems — Heat Sink meter on both frames. */
            fight->fighters[MD_FIGHTER_RIVAL].finisher_meter = fight->rr_meter_start;
        }
    }
    /* arena_radius already scaled once in reset_round via rr_arena_radius_mul */
    /* Reform Pack: soft mend between contacts (run-scoped Systems) — player only. */
    if (md_riftrun_has_system(rr, MD_SYS_REFORM) && !fight->rr_shared_hp) {
        MdFighter *p = &fight->fighters[MD_FIGHTER_PLAYER];
        p->hp += p->hp_max * 0.25f;
        if (p->hp > p->hp_max) {
            p->hp = p->hp_max;
        }
    }
    /* RF5: dogtag flash tell on Prime staredown (short / one-frame readable). */
    if (fight->rr_prime_equal) {
        fight->dogtag_flash = 0.22f;
    }
    md_riftrun_fire_node_whisper(game);
    md_riftrun_save_active(rr);
    game->scene = MD_SCENE_FIGHT;
}

bool md_riftrun_begin_loadout(MdGame *game, const MdMechLoadout *loadout)
{
    if (game == NULL || loadout == NULL) {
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
    rr->mech_loadout = *loadout;
    md_loadout_clamp(&rr->mech_loadout);
    md_loadout_sync_riftrun_legacy(rr);
    rr->pattern_whisper_fired = false;
    rr->finale_whisper_fired = false;
    rr->seed = (uint32_t)time(NULL) ^ (uint32_t)(game->profile.matches_played * 977u) ^
               (uint32_t)((uintptr_t)game & 0xFFFFFFFFu);

    md_rival_end_facet();
    md_rival_set_frozen(false);
    md_rival_begin_run(rr->seed);

    snprintf(game->menu.whisper, sizeof(game->menu.whisper),
             "Dogtag checked. Descent channel open.");
    game->menu.whisper_timer = 3.0f;
    md_riftrun_start_node_fight(game);
    return true;
}

bool md_riftrun_begin(MdGame *game, MdWeaponId player_weapon)
{
    if (game == NULL) {
        return false;
    }
    MdMechLoadout lo;
    md_loadout_default_starter((int)player_weapon, &lo);
    return md_riftrun_begin_loadout(game, &lo);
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

static void md_riftrun_save_ghost(MdGame *game, bool cleared, bool announce)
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
    g->loadout_filed = true;
    g->frame = (int)rr->frame;
    g->hardpoint_l = (int)rr->hardpoint[MD_HP_LEFT];
    g->hardpoint_r = (int)rr->hardpoint[MD_HP_RIGHT];
    g->active_hardpoint = rr->active_hardpoint;
    g->systems_mask = rr->systems_mask;
    g->mech_loadout = rr->mech_loadout;
    g->mech_canonical = rr->mech_canonical;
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

    if (announce) {
        snprintf(game->menu.whisper, sizeof(game->menu.whisper), "Echo Copy filed — %s",
                 g->title);
        game->menu.whisper_timer = 4.5f;
    }
}

static void md_riftrun_end_run(MdGame *game, bool cleared, bool save_ghost)
{
    MdRiftRunState *rr = &game->riftrun;
    if (rr->nodes_won > rr->best_nodes) {
        rr->best_nodes = rr->nodes_won;
    }
    bool first_clear = false;
    if (cleared) {
        rr->nodes_won = MD_RIFTRUN_NODES;
        if (rr->nodes_won > rr->best_nodes) {
            rr->best_nodes = rr->nodes_won;
        }
        rr->clears += 1;
        rr->boons_unlocked = true;
        game->profile.riftrun_cleared = true;
        first_clear = !game->profile.whisper_riftrun_seen;
        if (first_clear) {
            game->profile.whisper_riftrun_seen = true;
        }
        md_profile_save(&game->profile);
    }
    if (save_ghost && (cleared || rr->node >= 2)) {
        /* First clear keeps the reveal line; otherwise announce echo filing. */
        md_riftrun_save_ghost(game, cleared, !first_clear);
    }
    if (cleared) {
        if (first_clear) {
            /* RF5 identity reveal — must win over ghost-filing whisper. */
            snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                     "They were not contacts. They were drafts.");
            game->menu.whisper_timer = 5.5f;
        } else if (game->menu.whisper_timer < 0.5f) {
            snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                     "Frame recovered. Operator redundant.");
            game->menu.whisper_timer = 4.0f;
        }
    }
    md_riftrun_save_meta(rr);
    md_riftrun_clear_active_save();
    md_riftrun_clear_salvage(rr);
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
        int unowned = md_riftrun_unowned_salvage_count(rr, &game->profile);
        if (unowned > 0) {
            rr->awaiting_blueprint_file = true;
            rr->awaiting_draft = true;
            rr->draft_kind = MD_DRAFT_BLUEPRINT;
            rr->blueprint_pick_cursor = 0;
            md_riftrun_save_active(rr);
            game->match_over.cursor = MD_MATCH_OVER_RIFT_DRAFT;
            return true;
        }
        md_riftrun_end_run(game, true, true);
        game->match_over.cursor = MD_MATCH_OVER_HUB;
        return true;
    }

    /* RF3: Field Strip after odd clears; Bay Blacksite after even. Always draft 1..8. */
    rr->awaiting_draft = true;
    if (md_riftrun_cleared_opens_hangar(rr->node)) {
        md_riftrun_generate_hangar_offers(rr);
    } else {
        md_riftrun_generate_offers(rr);
    }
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

    if (rr->draft_kind == MD_DRAFT_HANGAR) {
        const MdPartOffer *po = &rr->part_offers[offer_index];
        if (!po->valid || po->part_id == MD_PART_INVALID) {
            return false;
        }
        rr->mech_loadout.slot[po->slot] = po->part_id;
        md_loadout_clamp(&rr->mech_loadout);
        if (md_loadout_validate(&rr->mech_loadout, NULL, 0) != MD_LOADOUT_OK) {
            return false;
        }
        md_riftrun_track_salvage(rr, po->part_id, &game->profile);
        md_loadout_sync_riftrun_legacy(rr);
        rr->player_weapon = rr->hardpoint[rr->active_hardpoint];
        rr->hangar_draft_done = true;
        memset(rr->part_offers, 0, sizeof(rr->part_offers));
        rr->hangar_offers[0] = rr->hangar_offers[1] = rr->hangar_offers[2] = MD_HANGAR_NONE;
        rr->draft_kind = MD_DRAFT_MUTATION;
        rr->awaiting_draft = false;
        rr->node += 1;
        md_riftrun_start_node_fight(game);
        return true;
    }

    MdMutationId id = rr->offers[offer_index];
    if (id == MD_MUT_NONE) {
        return false;
    }
    md_riftrun_push_stack(rr, id);
    md_riftrun_apply_pick_side_effects(rr, id);

    rr->awaiting_draft = false;
    rr->node += 1;
    rr->offers[0] = rr->offers[1] = rr->offers[2] = MD_MUT_NONE;
    md_riftrun_start_node_fight(game);
    return true;
}

int md_riftrun_unowned_salvage_count(const MdRiftRunState *rr, const MdProfile *profile)
{
    if (rr == NULL || profile == NULL) {
        return 0;
    }
    int n = 0;
    for (int i = 0; i < rr->salvage_count; ++i) {
        if (!md_profile_owns_part(profile, rr->salvage_ids[i])) {
            n += 1;
        }
    }
    return n;
}

bool md_riftrun_pick_blueprint(MdGame *game, int salvage_index)
{
    if (game == NULL) {
        return false;
    }
    MdRiftRunState *rr = &game->riftrun;
    if (!rr->awaiting_blueprint_file || rr->draft_kind != MD_DRAFT_BLUEPRINT) {
        return false;
    }
    MdPartId unowned[MD_RIFTRUN_SALVAGE_MAX];
    int n = 0;
    for (int i = 0; i < rr->salvage_count && n < MD_RIFTRUN_SALVAGE_MAX; ++i) {
        if (!md_profile_owns_part(&game->profile, rr->salvage_ids[i])) {
            unowned[n++] = rr->salvage_ids[i];
        }
    }
    if (n <= 0) {
        md_riftrun_end_run(game, true, true);
        game->match_over.cursor = MD_MATCH_OVER_HUB;
        return true;
    }
    if (salvage_index < 0 || salvage_index >= n) {
        salvage_index = 0;
    }
    md_profile_unlock_part(&game->profile, unowned[salvage_index]);
    md_profile_save(&game->profile);
    snprintf(game->menu.whisper, sizeof(game->menu.whisper), "Blueprint filed — %s",
             md_part_def(unowned[salvage_index]) != NULL
                 ? md_part_def(unowned[salvage_index])->name
                 : "part");
    game->menu.whisper_timer = 4.5f;
    rr->awaiting_blueprint_file = false;
    rr->awaiting_draft = false;
    md_riftrun_end_run(game, true, true);
    game->match_over.cursor = MD_MATCH_OVER_HUB;
    return true;
}

bool md_riftrun_advance_node(MdGame *game)
{
    if (game == NULL || !game->riftrun.active) {
        return false;
    }
    MdRiftRunState *rr = &game->riftrun;
    if (rr->awaiting_draft) {
        return false;
    }
    if (rr->node < 1 || rr->node > MD_RIFTRUN_NODES) {
        return false;
    }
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
    MdRiftRunState *rr = &game->riftrun;

    /* Keep run loadout in sync with live Hard-Swap. */
    if (fight->hard_swap_enabled && !rr->ghost_rematch) {
        rr->active_hardpoint = fight->active_hardpoint;
        rr->hardpoint[MD_HP_LEFT] = fight->hardpoint[MD_HP_LEFT];
        rr->hardpoint[MD_HP_RIGHT] = fight->hardpoint[MD_HP_RIGHT];
        rr->player_weapon = fight->selected_weapon;
    }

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
    if (g->loadout_filed) {
        rr->hardpoint[MD_HP_LEFT] = (MdWeaponId)g->hardpoint_l;
        rr->hardpoint[MD_HP_RIGHT] = (MdWeaponId)g->hardpoint_r;
        rr->active_hardpoint = g->active_hardpoint;
        if (rr->active_hardpoint < 0 || rr->active_hardpoint >= MD_HP_COUNT) {
            rr->active_hardpoint = MD_HP_LEFT;
        }
        rr->player_weapon = rr->hardpoint[rr->active_hardpoint];
        rr->frame = (MdFrameClass)g->frame;
        if (rr->frame < MD_FRAME_LIGHT || rr->frame >= MD_FRAME_CLASS_COUNT) {
            rr->frame = MD_FRAME_MID;
        }
        rr->systems_mask = g->systems_mask;
        if (g->mech_canonical) {
            rr->mech_loadout = g->mech_loadout;
            rr->mech_canonical = true;
            md_loadout_sync_riftrun_legacy(rr);
        }
    } else {
        rr->hardpoint[MD_HP_LEFT] = rr->player_weapon;
        rr->hardpoint[MD_HP_RIGHT] = md_riftrun_split_pair(rr->player_weapon);
        rr->active_hardpoint = MD_HP_LEFT;
        rr->frame = MD_FRAME_MID;
        rr->systems_mask = MD_SYS_NONE;
        md_loadout_sync_riftrun_from_mech(rr);
    }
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
    /* RF8 Echo Copy: moderate trust for filed habits — style, not train. */
    md_rival_run_set_trust_bonus(0.22f);
    snprintf(rr->contact_callsign, sizeof(rr->contact_callsign), "ECHO");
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
    snprintf(game->menu.whisper, sizeof(game->menu.whisper), "Descent resumed — node %d.",
             game->riftrun.node);
    game->menu.whisper_timer = 3.0f;
    if (game->riftrun.awaiting_draft) {
        if (game->riftrun.draft_kind == MD_DRAFT_BLUEPRINT) {
            game->riftrun.blueprint_pick_cursor = 0;
            game->scene = MD_SCENE_RIFT_DRAFT;
            return true;
        }
        bool regen = false;
        if (game->riftrun.draft_kind == MD_DRAFT_HANGAR) {
            regen = true;
            for (int i = 0; i < MD_RIFTRUN_OFFER_COUNT; ++i) {
                const MdPartOffer *po = &game->riftrun.part_offers[i];
                if (po->valid && po->part_id != MD_PART_INVALID) {
                    regen = false;
                    break;
                }
            }
            if (regen) {
                md_riftrun_generate_hangar_offers(&game->riftrun);
            }
        } else {
            regen = true;
            for (int i = 0; i < MD_RIFTRUN_OFFER_COUNT; ++i) {
                if (game->riftrun.offers[i] != MD_MUT_NONE) {
                    regen = false;
                    break;
                }
            }
            if (regen) {
                md_riftrun_generate_offers(&game->riftrun);
            }
        }
        game->riftrun.draft_cursor = 0;
        game->scene = MD_SCENE_RIFT_DRAFT;
        return true;
    }
    md_riftrun_start_node_fight(game);
    return true;
}

bool md_riftrun_try_resume(MdGame *game)
{
    /* Never cold-jump into a fight from boot — surface a whisper and let Bay 7 → Descent. */
    if (game == NULL || !md_riftrun_crash_save_exists()) {
        return false;
    }
    snprintf(game->menu.whisper, sizeof(game->menu.whisper),
             "A Descent waits. Open DESCENT → Continue.");
    game->menu.whisper_timer = 5.0f;
    return false;
}
