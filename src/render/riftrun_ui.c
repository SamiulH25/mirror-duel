#include "render/riftrun_ui.h"

#include "audio/audio.h"
#include "fight/input.h"
#include "loadout/loadout.h"
#include "loadout/loadout_profile.h"
#include "parts/parts.h"
#include "render/garage.h"
#include "render/mech_render.h"
#include "render/menu.h"
#include "riftrun/riftrun.h"

#include "raylib.h"
#include "render/palette.h"

#include <math.h>
#include <stdio.h>

static const Color kPanelBg = {10, 11, 14, 235};
static const Color kPanelEdge = {48, 44, 40, 255};
static const Color kTitle = {235, 225, 210, 255};
static const Color kMuted = {150, 145, 138, 220};
static const Color kHint = {170, 160, 148, 210};
static const Color kEmber = MD_COL_HOT;
static const Color kEmberHot = MD_COL_HOT_HI;
static const Color kMercury = MD_COL_COLD;
static const Color kMercuryHot = MD_COL_COLD_HI;
static const Color kWarn = MD_COL_HOT;

static void md_riftrun_draft_draw_preview(const MdMechLoadout *loadout, int px, int py, int pw, int ph,
                                          float yaw, bool ember)
{
    if (loadout == NULL || pw < 120 || ph < 120) {
        return;
    }
    MdDerivedStats stats;
    if (md_loadout_derive_stats(loadout, &stats) != MD_LOADOUT_OK) {
        return;
    }
    float t = (float)GetTime();
    DrawRectangleLinesEx((Rectangle){(float)px, (float)py, (float)pw, (float)ph}, 1.5f, kPanelEdge);
    DrawText("FRAME PREVIEW", px + 8, py - 16, 12, Fade(kMuted, 0.9f));
    BeginScissorMode(px, py, pw, ph);
    ClearBackground((Color){24, 22, 20, 255});
    Camera3D cam = {0};
    cam.position = (Vector3){sinf(yaw) * 4.6f, 2.4f, cosf(yaw) * 4.6f};
    cam.target = (Vector3){0.0f, 1.0f, 0.0f};
    cam.up = (Vector3){0.0f, 1.0f, 0.0f};
    cam.fovy = 32.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    BeginMode3D(cam);
    md_mech_render_preview(loadout, &stats, yaw + PI * 0.5f, t, ember);
    EndMode3D();
    EndScissorMode();
}

void md_riftrun_ui_open(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->scene_before_controls = MD_SCENE_MENU;
    game->rift_lobby.cursor = 0;
    game->rift_lobby.mode = 0;
    game->scene = MD_SCENE_RIFT_RUN;
}

static void md_riftrun_ui_begin_armory(MdGame *game)
{
    /* Starting a fresh run abandons any crash-resume save. */
    if (md_riftrun_crash_save_exists() && !game->riftrun.active) {
        md_riftrun_clear_active_save();
    }
    game->riftrun.pending_armory = true;
    md_garage_init(game, true);
    game->scene = MD_SCENE_GARAGE;
}

void md_riftrun_ui_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    MdRiftLobbyState *lb = &game->rift_lobby;

    if (lb->mode == 1) {
        int n = md_riftrun_ghost_count();
        int rows = n + 1; /* ghosts + Back */
        if (n <= 0) {
            lb->mode = 0;
            lb->cursor = 0;
            return;
        }
        if (md_input_menu_navigate(&lb->cursor, rows, 1)) {
            md_audio_play(MD_SFX_UI_MOVE);
        }
        if (md_input_menu_confirm()) {
            md_audio_play(MD_SFX_UI_CONFIRM);
            if (lb->cursor >= n) {
                lb->mode = 0;
                lb->cursor = md_riftrun_crash_save_exists() ? 1 : 0;
            } else if (md_riftrun_begin_ghost(game, lb->cursor)) {
                return;
            }
        }
        if (md_input_menu_back()) {
            md_audio_play(MD_SFX_UI_MOVE);
            lb->mode = 0;
            lb->cursor = md_riftrun_crash_save_exists() ? 1 : 0;
        }
        return;
    }

    const bool can_continue = md_riftrun_crash_save_exists();
    /* rows: [Continue?] Begin, Face Ghosts, Back */
    const int rows = can_continue ? 4 : 3;
    if (md_input_menu_navigate(&lb->cursor, rows, 1)) {
        md_audio_play(MD_SFX_UI_MOVE);
    }
    if (md_input_menu_confirm()) {
        int begin_i = can_continue ? 1 : 0;
        int ghosts_i = can_continue ? 2 : 1;
        int back_i = can_continue ? 3 : 2;

        if (can_continue && lb->cursor == 0) {
            md_audio_play(MD_SFX_UI_CONFIRM);
            if (!md_riftrun_continue(game)) {
                snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                         "Could not resume — save was incomplete.");
                game->menu.whisper_timer = 3.5f;
                md_riftrun_clear_active_save();
            }
            return;
        }
        if (lb->cursor == begin_i) {
            if (!md_riftrun_unlocked(&game->profile)) {
                md_audio_play(MD_SFX_UI_MOVE);
                snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                         "Clear the tutorial duel — or fight three live matches.");
                game->menu.whisper_timer = 3.5f;
            } else {
                md_audio_play(MD_SFX_UI_CONFIRM);
                md_riftrun_ui_begin_armory(game);
            }
            return;
        }
        if (lb->cursor == ghosts_i) {
            if (md_riftrun_ghost_count() <= 0) {
                md_audio_play(MD_SFX_UI_MOVE);
                snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                         "No Echo Copies yet. Survive past node 2.");
                game->menu.whisper_timer = 3.5f;
            } else {
                md_audio_play(MD_SFX_UI_CONFIRM);
                lb->mode = 1;
                lb->cursor = 0;
            }
            return;
        }
        if (lb->cursor == back_i) {
            md_audio_play(MD_SFX_UI_CONFIRM);
            md_menu_init(game);
            return;
        }
    }
    if (md_input_menu_back()) {
        md_audio_play(MD_SFX_UI_MOVE);
        md_menu_init(game);
    }
}

void md_riftrun_ui_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float t = (float)GetTime();
    const float pulse = 0.5f + 0.5f * sinf(t * 2.4f);
    const float ember_line = 0.55f + 0.45f * sinf(t * 3.1f);
    const bool can_continue = md_riftrun_crash_save_exists();

    DrawRectangle(0, 0, sw, sh, kPanelBg);
    DrawRectangleLinesEx((Rectangle){18.0f, 18.0f, (float)(sw - 36), (float)(sh - 36)}, 2.0f,
                         kPanelEdge);
    DrawRectangle(0, 0, sw, 8, Fade(kEmber, 0.12f + 0.06f * pulse));
    DrawRectangle(0, sh - 8, sw, 8, Fade(kMercury, 0.10f + 0.05f * pulse));

    DrawText("MIRROR DUEL", (sw - MeasureText("MIRROR DUEL", 18)) / 2, 28, 18, Fade(kMuted, 0.85f));

    const char *title = "DESCENT";
    int title_size = 42;
    int tw = MeasureText(title, title_size);
    int title_x = (sw - tw) / 2;
    int title_y = 52;
    DrawRectangle(title_x, title_y + title_size + 6, tw, 3, Fade(kEmber, 0.35f + 0.45f * ember_line));
    DrawRectangle(title_x + (int)(tw * 0.15f), title_y + title_size + 6, (int)(tw * 0.70f), 3,
                  Fade(kEmberHot, 0.55f + 0.40f * ember_line));
    DrawText(title, title_x + 1, title_y + 1, title_size, Fade(BLACK, 0.45f));
    DrawText(title, title_x, title_y, title_size, kTitle);

    char sub[96];
    snprintf(sub, sizeof(sub), "Best node %d  ·  Clears %d  ·  Full Descent — 9 nodes.",
             game->riftrun.best_nodes, game->riftrun.clears);
    DrawText(sub, (sw - MeasureText(sub, 18)) / 2, 112, 18, kMuted);

    if (game->rift_lobby.mode == 1) {
        DrawText("ECHO COPIES", (sw - MeasureText("ECHO COPIES", 22)) / 2, 150, 22,
                 kMercuryHot);
        int n = md_riftrun_ghost_count();
        float y = 200.0f;
        for (int i = 0; i < n; ++i) {
            const MdRiftGhost *g = md_riftrun_ghost_at(i);
            if (g == NULL) {
                continue;
            }
            bool sel = (game->rift_lobby.cursor == i);
            char row[128];
            snprintf(row, sizeof(row), "%s  ·  node %d%s", g->title, g->nodes_reached,
                     g->cleared ? "  ·  CLEAR" : "");
            Color c = sel ? kEmberHot : kHint;
            if (sel) {
                DrawRectangle(48, (int)y - 4, sw - 96, 32, (Color){22, 18, 16, 220});
                DrawRectangle(48, (int)y - 4, 4, 32, Fade(kEmber, 0.7f + 0.3f * pulse));
            }
            DrawText(row, 64, (int)y, 20, c);
            y += 36.0f;
        }
        bool back_sel = (game->rift_lobby.cursor == n);
        if (back_sel) {
            DrawRectangle(48, (int)y + 4, sw - 96, 32, (Color){22, 18, 16, 220});
        }
        DrawText("Back", 64, (int)y + 8, 20, back_sel ? kEmberHot : kMuted);
        DrawText("Enter · A  rematch  ·  Back · B  lobby",
                 (sw - MeasureText("Enter · A  rematch  ·  Back · B  lobby", 16)) / 2, sh - 48, 16,
                 Fade(kMuted, 0.90f));
        return;
    }

    const char *rows[4];
    int row_n = 0;
    if (can_continue) {
        rows[row_n++] = "Continue Descent";
    }
    rows[row_n++] = "Begin Descent";
    rows[row_n++] = "Echo Copies";
    rows[row_n++] = "Back";

    float y = 190.0f;
    for (int i = 0; i < row_n; ++i) {
        bool sel = (game->rift_lobby.cursor == i);
        int begin_i = can_continue ? 1 : 0;
        int ghosts_i = can_continue ? 2 : 1;
        bool locked = (i == begin_i && !md_riftrun_unlocked(&game->profile)) ||
                      (i == ghosts_i && md_riftrun_ghost_count() <= 0);
        Color c = locked ? (Color){70, 72, 76, 160} : (sel ? kEmberHot : kHint);
        if (sel && !locked) {
            DrawRectangle(48, (int)y - 6, sw - 96, 40, (Color){22, 18, 16, 220});
            DrawRectangle(48, (int)y - 6, 4, 40, Fade(kEmber, 0.7f + 0.3f * pulse));
        }
        DrawText(rows[i], 64, (int)y, 24, c);
        if (can_continue && i == 0 && sel) {
            DrawText("Crash resume — same seed, same stack", 64, (int)y + 26, 14,
                     Fade(kMercury, 0.85f));
            y += 18.0f;
        }
        y += 48.0f;
    }

    DrawText("Armory once. Field Strip / Bay draft after each win. Loss drops gear.",
             (sw - MeasureText("Armory once. Field Strip / Bay draft after each win. Loss drops gear.",
                               16)) /
                 2,
             sh - 48, 16, Fade(kMuted, 0.85f));
}

void md_riftrun_draft_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    MdRiftRunState *rr = &game->riftrun;

    if (rr->draft_kind == MD_DRAFT_BLUEPRINT) {
        int unowned = md_riftrun_unowned_salvage_count(rr, &game->profile);
        if (unowned <= 0) {
            md_riftrun_pick_blueprint(game, 0);
            return;
        }
        if (md_input_menu_navigate(&rr->blueprint_pick_cursor, unowned, 1)) {
            md_audio_play(MD_SFX_UI_MOVE);
        }
        if (md_input_menu_confirm()) {
            md_audio_play(MD_SFX_UI_CONFIRM);
            md_riftrun_pick_blueprint(game, rr->blueprint_pick_cursor);
        }
        if (md_input_menu_back()) {
            md_audio_play(MD_SFX_UI_MOVE);
            md_riftrun_pick_blueprint(game, 0);
        }
        return;
    }

    if (md_input_menu_navigate(&rr->draft_cursor, MD_RIFTRUN_OFFER_COUNT, 1)) {
        md_audio_play(MD_SFX_UI_MOVE);
    }
    if (md_input_menu_confirm()) {
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_riftrun_pick_offer(game, rr->draft_cursor);
        return;
    }
    if (md_input_menu_back()) {
        md_audio_play(MD_SFX_UI_MOVE);
        md_riftrun_abort_to_hub(game);
        md_menu_init(game);
    }
}

void md_riftrun_draft_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float t = (float)GetTime();
    const float pulse = 0.5f + 0.5f * sinf(t * 2.6f);
    const float ember_line = 0.55f + 0.45f * sinf(t * 3.1f);
    const MdRiftRunState *rr = &game->riftrun;

    DrawRectangle(0, 0, sw, sh, kPanelBg);
    DrawRectangleLinesEx((Rectangle){18.0f, 18.0f, (float)(sw - 36), (float)(sh - 36)}, 2.0f,
                         kPanelEdge);
    DrawRectangle(0, 0, sw, 8, Fade(kEmber, 0.12f + 0.06f * pulse));
    DrawRectangle(0, sh - 8, sw, 8, Fade(kMercury, 0.10f + 0.05f * pulse));

    DrawText("MIRROR DUEL", (sw - MeasureText("MIRROR DUEL", 18)) / 2, 28, 18, Fade(kMuted, 0.85f));

    char head[64];
    if (rr->draft_kind == MD_DRAFT_BLUEPRINT) {
        snprintf(head, sizeof(head), "BLUEPRINT FILING  ·  one salvage permit");
    } else if (rr->draft_kind == MD_DRAFT_HANGAR) {
        snprintf(head, sizeof(head), "FIELD STRIP  ·  Corps stamp  ·  Node %d", rr->node);
    } else {
        snprintf(head, sizeof(head), "BAY DRAFT  ·  Blacksite  ·  Node %d", rr->node);
    }
    int hw = MeasureText(head, 26);
    int hx = (sw - hw) / 2;
    DrawRectangle(hx, 78, hw, 3, Fade(kEmber, 0.35f + 0.45f * ember_line));
    DrawText(head, hx + 1, 49, 26, Fade(BLACK, 0.45f));
    DrawText(head, hx, 48, 26, kTitle);
    const char *subline = "Blacksite law / kit / imprint. Stacks for this Descent only.";
    if (rr->draft_kind == MD_DRAFT_BLUEPRINT) {
        subline = "File exactly one salvaged part into permanent blueprints.";
    } else if (rr->draft_kind == MD_DRAFT_HANGAR) {
        subline = "Modular fittings — run-scoped SALVAGE until cleared or lost.";
    }
    DrawText(subline, (sw - MeasureText(subline, 16)) / 2, 92, 16, kMuted);

    MdMechLoadout preview_lo = rr->mech_loadout;
    if (rr->draft_kind == MD_DRAFT_HANGAR) {
        const MdPartOffer *po = &rr->part_offers[rr->draft_cursor];
        if (po->valid && po->part_id != MD_PART_INVALID) {
            preview_lo.slot[po->slot] = po->part_id;
        }
    } else if (rr->draft_kind == MD_DRAFT_BLUEPRINT) {
        MdPartId unowned[MD_RIFTRUN_SALVAGE_MAX];
        int n = 0;
        for (int i = 0; i < rr->salvage_count && n < MD_RIFTRUN_SALVAGE_MAX; ++i) {
            if (!md_profile_owns_part(&game->profile, rr->salvage_ids[i])) {
                unowned[n++] = rr->salvage_ids[i];
            }
        }
        if (n > 0) {
            int pick = rr->blueprint_pick_cursor;
            if (pick < 0 || pick >= n) {
                pick = 0;
            }
            const MdPartDef *def = md_part_def(unowned[pick]);
            if (def != NULL) {
                preview_lo.slot[def->slot] = unowned[pick];
            }
        }
    }
    if (sw >= 1024) {
        int pw = 240;
        int ph = 280;
        int px = sw - pw - 36;
        int py = 120;
        md_riftrun_draft_draw_preview(&preview_lo, px, py, pw, ph, t * 0.18f, true);
    }

    if (rr->draft_kind == MD_DRAFT_BLUEPRINT) {
        MdPartId unowned[MD_RIFTRUN_SALVAGE_MAX];
        int n = 0;
        for (int i = 0; i < rr->salvage_count && n < MD_RIFTRUN_SALVAGE_MAX; ++i) {
            if (!md_profile_owns_part(&game->profile, rr->salvage_ids[i])) {
                unowned[n++] = rr->salvage_ids[i];
            }
        }
        float y = 160.0f;
        for (int i = 0; i < n; ++i) {
            bool sel = (rr->blueprint_pick_cursor == i);
            const MdPartDef *def = md_part_def(unowned[i]);
            if (sel) {
                DrawRectangle(48, (int)y - 4, sw - 96, 36, (Color){22, 20, 18, 230});
                DrawRectangle(48, (int)y - 4, 4, 36, kEmber);
            }
            char row[96];
            snprintf(row, sizeof(row), "%s  ·  %s", def != NULL ? md_part_slot_name(def->slot) : "?",
                     def != NULL ? def->name : "unknown");
            DrawText(row, 64, (int)y, 20, sel ? kEmberHot : kHint);
            DrawText("SALVAGE", 64, (int)y + 22, 14, kMercury);
            y += 48.0f;
        }
        DrawText("Enter · A  file blueprint  ·  Back · B  skip (file first)",
                 (sw - MeasureText("Enter · A  file blueprint  ·  Back · B  skip (file first)", 16)) /
                     2,
                 sh - 42, 16, Fade(kMuted, 0.9f));
        return;
    }

    /* Loadout strip — Frame / Systems / Blacksite */
    {
        int x = 48;
        char fr[48];
        snprintf(fr, sizeof(fr), "FRAME %s", md_riftrun_frame_name(rr->frame));
        DrawText(fr, x, 118, 14, kEmberHot);
        x += MeasureText(fr, 14) + 18;
        DrawText("SYS", x, 118, 14, kMercury);
        x += 36;
        if (rr->systems_mask == 0) {
            DrawText("—", x, 118, 14, kMuted);
            x += 24;
        } else {
            if (md_riftrun_has_system(rr, MD_SYS_BOOST)) {
                DrawText("Boost", x, 118, 14, kHint);
                x += MeasureText("Boost", 14) + 10;
            }
            if (md_riftrun_has_system(rr, MD_SYS_HEAT_SINK)) {
                DrawText("Heat", x, 118, 14, kHint);
                x += MeasureText("Heat", 14) + 10;
            }
            if (md_riftrun_has_system(rr, MD_SYS_REFORM)) {
                DrawText("Reform", x, 118, 14, kHint);
                x += MeasureText("Reform", 14) + 10;
            }
            if (md_riftrun_has_system(rr, MD_SYS_RADAR)) {
                DrawText("Radar", x, 118, 14, kHint);
                x += MeasureText("Radar", 14) + 10;
            }
        }
        if (rr->stack_count > 0) {
            x += 12;
            DrawText("BLACKSITE", x, 118, 14, kMercury);
            x += 88;
            for (int i = 0; i < rr->stack_count; ++i) {
                const char *nm = md_riftrun_mut_name(rr->stack[i]);
                int w = MeasureText(nm, 14) + 16;
                DrawRectangle(x, 114, w, 22, (Color){24, 22, 20, 230});
                DrawRectangleLinesEx((Rectangle){(float)x, 114.0f, (float)w, 22.0f}, 1.0f,
                                     Fade(kPanelEdge, 0.8f));
                DrawText(nm, x + 8, 118, 14, kHint);
                x += w + 8;
                if (x > sw - 80) {
                    break;
                }
            }
        }
    }

    const int card_w = (sw - 120) / 3;
    const int card_h = 220;
    const int card_y = sh / 2 - 20;
    for (int i = 0; i < MD_RIFTRUN_OFFER_COUNT; ++i) {
        int x = 40 + i * (card_w + 20);
        bool sel = (rr->draft_cursor == i);
        MdMutationId id = rr->offers[i];
        Color edge = sel ? Fade(kEmberHot, 0.75f + 0.25f * pulse) : kPanelEdge;
        DrawRectangle(x, card_y, card_w, card_h, (Color){18, 16, 14, 240});
        DrawRectangleLinesEx((Rectangle){(float)x, (float)card_y, (float)card_w, (float)card_h},
                             sel ? 3.0f : 1.5f, edge);
        if (sel) {
            DrawRectangle(x, card_y, 4, card_h, Fade(kEmber, 0.7f + 0.3f * pulse));
        }
        if (rr->draft_kind == MD_DRAFT_HANGAR) {
            const MdPartOffer *po = &rr->part_offers[i];
            if (!po->valid || po->part_id == MD_PART_INVALID) {
                DrawText(md_part_slot_name(po->slot), x + 16, card_y + 18, 14, kMuted);
                DrawText("NO OFFER", x + 16, card_y + 48, 22, kMuted);
                DrawText(po->invalid_reason[0] != '\0' ? po->invalid_reason : "incompatible",
                         x + 16, card_y + 96, 16, kWarn);
                continue;
            }
            const MdPartDef *def = md_part_def(po->part_id);
            const MdPartDef *cur = md_part_def(rr->mech_loadout.slot[po->slot]);
            MdDerivedStats before;
            MdDerivedStats after;
            md_loadout_derive_stats(&rr->mech_loadout, &before);
            MdMechLoadout trial = rr->mech_loadout;
            trial.slot[po->slot] = po->part_id;
            md_loadout_derive_stats(&trial, &after);
            DrawText(md_part_slot_name(po->slot), x + 16, card_y + 18, 14, kMercuryHot);
            DrawText(def != NULL ? def->name : "?", x + 16, card_y + 44, 20, sel ? kEmberHot : kTitle);
            if (cur != NULL) {
                char swap[96];
                snprintf(swap, sizeof(swap), "Replaces %s", cur->name);
                DrawText(swap, x + 16, card_y + 72, 14, kMuted);
            }
            char delta[96];
            snprintf(delta, sizeof(delta), "AP %+.0f  DEF %+.2f  LOAD %+.1f", after.ap - before.ap,
                     after.defense - before.defense, after.total_mass - before.total_mass);
            DrawText(delta, x + 16, card_y + 96, 14, kHint);
            DrawText("SALVAGE", x + 16, card_y + card_h - 36, 14, kMercury);
            continue;
        }
        if (id == MD_MUT_NONE) {
            DrawText("—", x + card_w / 2 - 8, card_y + card_h / 2, 28, kMuted);
            continue;
        }
        const MdMutationDef *d = md_riftrun_mut_def(id);
        const char *kind = md_riftrun_mut_kind_label(d->kind);
        Color kind_c = kEmber;
        if (d->kind == MD_MUT_KIND_KIT) {
            kind_c = kEmberHot;
        } else if (d->kind == MD_MUT_KIND_RIVAL) {
            kind_c = kMercury;
        } else if (d->kind == MD_MUT_KIND_BOON) {
            kind_c = kMercuryHot;
        }
        DrawText(kind, x + 16, card_y + 18, 14, kind_c);
        DrawText(d->name, x + 16, card_y + 48, 26, sel ? kEmberHot : kTitle);
        DrawText(d->blurb, x + 16, card_y + 96, 16, kHint);
        if (d->next_only) {
            DrawText("Next contact only", x + 16, card_y + card_h - 36, 14, kEmber);
        } else if (d->stackable) {
            DrawText("Stacks +", x + 16, card_y + card_h - 36, 14, kMercury);
        } else {
            DrawText("BLACKSITE", x + 16, card_y + card_h - 36, 14, Fade(kMuted, 0.85f));
        }
    }

    DrawText("Enter · A  stamp  ·  Back · B  abort sortie",
             (sw - MeasureText("Enter · A  stamp  ·  Back · B  abort sortie", 16)) / 2, sh - 42, 16,
             Fade(kMuted, 0.9f));
}
