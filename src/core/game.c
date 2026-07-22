#include "core/game.h"

#include "audio/audio.h"
#include "core/profile.h"
#include "core/settings.h"
#include "facet/facet.h"
#include "fight/fight.h"
#include "fight/input.h"
#include "render/controls.h"
#include "render/credits.h"
#include "render/menu.h"
#include "render/pause.h"
#include "render/present.h"
#include "render/render.h"
#include "render/settings_ui.h"
#include "render/stats.h"
#include "render/trials_ui.h"
#include "render/garage.h"
#include "render/riftrun_ui.h"
#include "render/weapon_select.h"
#include "render/arena_select.h"
#include "riftrun/riftrun.h"
#include "rival/rival.h"
#include "trial/trial.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <stdio.h>
#include <string.h>

static void md_game_clear_fusion(MdGame *game)
{
    game->fight.fusion_active = false;
    game->fight.fusion_len = 0;
    game->fight.fusion_index = 0;
    memset(game->fight.fusion_queue, 0, sizeof(game->fight.fusion_queue));
}

static void md_game_sync_selected_weapon(MdGame *game)
{
    MdWeaponId player_w = game->fight.selected_weapon;
    if (player_w < 0 || player_w >= MD_WEAPON_COUNT) {
        player_w = MD_WEAPON_EMBER_BLADES;
        game->fight.selected_weapon = player_w;
    }
    MdWeaponId rival_w = game->fight.rival_weapon;
    if (!game->fight.asymmetric_weapons || rival_w < 0 || rival_w >= MD_WEAPON_COUNT) {
        rival_w = player_w;
        game->fight.rival_weapon = rival_w;
    }
    game->fight.fighters[MD_FIGHTER_PLAYER].weapon = player_w;
    game->fight.fighters[MD_FIGHTER_RIVAL].weapon = rival_w;
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_PLAYER], player_w);
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_RIVAL], rival_w);
}

/* Start (or restart) one Facet Fusion / Face Facet leg. Preserves fusion_* fields. */
static bool md_game_start_facet_slot(MdGame *game, int slot)
{
    if (game == NULL || slot < 0 || slot >= MD_FACET_MAX || !game->facets.slots[slot].occupied) {
        return false;
    }
    MdMlp facet_net;
    if (!md_facet_load_weights(&game->facets.slots[slot], &facet_net)) {
        return false;
    }
    md_rival_end_facet();
    if (!md_rival_begin_facet(&facet_net)) {
        return false;
    }

    bool fusion = game->fight.fusion_active;
    int fusion_len = game->fight.fusion_len;
    int fusion_index = game->fight.fusion_index;
    int fusion_queue[MD_FACET_MAX];
    memcpy(fusion_queue, game->fight.fusion_queue, sizeof(fusion_queue));

    MdWeaponId w = (MdWeaponId)game->facets.slots[slot].weapon;
    if (w < 0 || w >= MD_WEAPON_COUNT) {
        w = (MdWeaponId)game->profile.last_weapon;
    }
    if (w < 0 || w >= MD_WEAPON_COUNT) {
        w = MD_WEAPON_EMBER_BLADES;
    }

    game->fight.frozen_rival = true;
    game->fight.facet_duel = true;
    game->fight.facet_slot = slot;
    game->fight.facet_arch = (int)game->facets.slots[slot].arch;
    game->facets.active_slot = slot;
    game->facets.pending_arch = (int)MD_FACET_NONE;
    game->fight.selected_weapon = w;
    game->fight.rival_weapon = w;
    game->fight.asymmetric_weapons = false;
    game->fight.practice_mode = false;
    game->fight.practice_infinite_hp = false;
    game->fight.practice_drill = MD_DRILL_OFF;
    game->fight.tutorial_active = false;
    game->fight.trial_active = false;
    if (game->facets.slots[slot].arena_id >= 0) {
        game->fight.arena_id = game->facets.slots[slot].arena_id;
    }
    md_settings_apply_to_fight(&game->settings, &game->fight);
    md_fight_reset_match(&game->fight);

    game->fight.fusion_active = fusion;
    game->fight.fusion_len = fusion_len;
    game->fight.fusion_index = fusion_index;
    memcpy(game->fight.fusion_queue, fusion_queue, sizeof(game->fight.fusion_queue));
    game->fight.facet_duel = true;
    game->fight.facet_slot = slot;
    game->fight.facet_arch = (int)game->facets.slots[slot].arch;
    game->fight.frozen_rival = true;
    game->fight.selected_weapon = w;
    game->fight.rival_weapon = w;
    md_game_sync_selected_weapon(game);
    game->scene = MD_SCENE_FIGHT;
    return true;
}

bool md_game_begin_fusion(MdGame *game)
{
    if (game == NULL) {
        return false;
    }
    int queue[MD_FACET_MAX];
    int n = md_facet_build_fusion_queue(&game->facets, queue, MD_FACET_MAX);
    if (n < 2) {
        return false;
    }
    memcpy(game->fight.fusion_queue, queue, sizeof(int) * (size_t)n);
    for (int i = n; i < MD_FACET_MAX; ++i) {
        game->fight.fusion_queue[i] = -1;
    }
    game->fight.fusion_len = n;
    game->fight.fusion_index = 0;
    game->fight.fusion_active = true;
    if (!md_game_start_facet_slot(game, queue[0])) {
        md_game_clear_fusion(game);
        return false;
    }
    return true;
}

static bool md_game_fusion_advance(MdGame *game)
{
    if (game == NULL || !game->fight.fusion_active) {
        return false;
    }
    int next = game->fight.fusion_index + 1;
    if (next >= game->fight.fusion_len) {
        return false;
    }
    game->fight.fusion_index = next;
    int slot = game->fight.fusion_queue[next];
    return md_game_start_facet_slot(game, slot);
}

static void md_game_begin_rematch(MdGame *game, bool swap_arms, bool frozen)
{
    /* Fusion rematch = same facet leg (ignore swap/past-self). */
    if (game->fight.fusion_active && !swap_arms && !frozen) {
        int slot = game->fight.fusion_queue[game->fight.fusion_index];
        if (md_game_start_facet_slot(game, slot)) {
            game->match_over.cursor = MD_MATCH_OVER_REMATCH;
            return;
        }
    }
    if (swap_arms) {
        MdWeaponId pw = game->fight.selected_weapon;
        MdWeaponId rw = game->fight.rival_weapon;
        game->fight.selected_weapon = rw;
        game->fight.rival_weapon = pw;
        game->fight.asymmetric_weapons = (pw != rw) ? true : game->fight.asymmetric_weapons;
        if (pw != rw) {
            game->fight.asymmetric_weapons = true;
        }
    }
    md_rival_end_facet();
    md_game_clear_fusion(game);
    game->fight.facet_duel = false;
    game->fight.facet_slot = -1;
    game->fight.facet_arch = (int)MD_FACET_NONE;
    game->facets.active_slot = -1;
    md_rival_set_frozen(frozen);
    game->fight.frozen_rival = frozen;
    if (frozen && !md_rival_has_snapshot()) {
        md_rival_capture_snapshot();
    }
    if (!frozen) {
        md_rival_capture_snapshot();
    }
    md_settings_apply_to_fight(&game->settings, &game->fight);
    md_fight_reset_match(&game->fight);
    md_game_sync_selected_weapon(game);
    game->match_over.cursor = MD_MATCH_OVER_REMATCH;
    game->scene = MD_SCENE_FIGHT;
}

void md_game_init(MdGame *game)
{
    memset(game, 0, sizeof(*game));
    game->tick = 0;
    game->quit = false;

    md_audio_init();
    md_input_bindings_init();
    md_settings_load(&game->settings);
    md_settings_apply_display(&game->settings);
    md_audio_apply_volumes(&game->settings);
    md_profile_load(&game->profile);
    md_facet_collection_load(&game->facets);
    md_trial_progress_load(&game->trials);
    md_riftrun_init(&game->riftrun);
    md_riftrun_load_meta(&game->riftrun);
    if (game->profile.riftrun_cleared) {
        game->riftrun.boons_unlocked = true;
    }
    md_rival_init();
    md_fight_init(&game->fight);
    game->fight.facet_slot = -1;
    game->fight.facet_arch = (int)MD_FACET_NONE;
    md_settings_apply_to_fight(&game->settings, &game->fight);
    game->fight.rival_awakening = md_rival_awakening();
    game->fight.player_legend = (int)md_profile_legend(&game->profile);
    game->match_over.cursor = MD_MATCH_OVER_REMATCH;
    md_render_init(game);
    (void)md_riftrun_try_resume(game); /* whisper if crash save waits */
    md_menu_begin_boot(game);
}

void md_game_shutdown(MdGame *game)
{
    md_audio_set_music(MD_MUSIC_NONE);
    md_settings_save(&game->settings);
    md_profile_save(&game->profile);
    md_rival_shutdown();
    md_render_shutdown();
    md_audio_shutdown();
    (void)game;
}

void md_game_fixed_update(MdGame *game, float dt)
{
    if (game->scene == MD_SCENE_FIGHT) {
        if (game->fight.frozen_rival != md_rival_is_frozen()) {
            md_rival_set_frozen(game->fight.frozen_rival);
        }

        md_fight_update(&game->fight, dt, &game->camera);
        md_trial_tick(game, dt);
        md_riftrun_tick(game, dt);

        /* RF1: age Corps radio whispers during Descent fights. */
        if (game->menu.whisper_timer > 0.0f) {
            game->menu.whisper_timer -= dt;
            if (game->menu.whisper_timer < 0.0f) {
                game->menu.whisper_timer = 0.0f;
            }
        }

        if (game->fight.match_over) {
            game->match_over.crystallize_glyph = 0.0f;
            game->match_over.cursor = MD_MATCH_OVER_REMATCH;
            if (game->fight.trial_active) {
                md_trial_on_round_resolved(game);
                game->fight.trial_active = false;
            } else if (game->fight.rift_run_active || game->fight.ghost_rematch ||
                       game->riftrun.active) {
                md_riftrun_on_match_over(game);
            } else if (game->fight.facet_duel) {
                bool fusion = game->fight.fusion_active;
                int fusion_len = game->fight.fusion_len;
                int fusion_index = game->fight.fusion_index;
                bool player_won = (game->fight.match_winner == MD_FIGHTER_PLAYER);
                if (player_won) {
                    md_facet_mark_defeated(&game->facets, game->fight.facet_slot);
                }
                md_rival_end_facet();
                md_rival_set_frozen(false);
                game->fight.frozen_rival = false;
                game->fight.facet_duel = false;
                game->fight.facet_slot = -1;
                game->fight.facet_arch = (int)MD_FACET_NONE;
                game->facets.active_slot = -1;

                if (fusion) {
                    bool more = player_won && (fusion_index + 1) < fusion_len;
                    if (more) {
                        game->fight.fusion_active = true;
                        game->fight.fusion_len = fusion_len;
                        game->fight.fusion_index = fusion_index;
                        game->match_over.cursor = MD_MATCH_OVER_FUSION_NEXT;
                        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                                 "Facet cracked — %d remain", fusion_len - fusion_index - 1);
                        game->menu.whisper_timer = 3.5f;
                    } else if (player_won) {
                        md_game_clear_fusion(game);
                        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                                 "Fusion sealed. The wall remembers.");
                        game->menu.whisper_timer = 5.0f;
                        game->match_over.cursor = MD_MATCH_OVER_HUB;
                    } else {
                        md_game_clear_fusion(game);
                        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                                 "Fusion breaks. The wall waits.");
                        game->menu.whisper_timer = 4.0f;
                        game->match_over.cursor = MD_MATCH_OVER_HUB;
                    }
                }
            } else if (!game->fight.practice_mode) {
                md_rival_on_match_end();
                md_profile_on_match_end(&game->profile, &game->fight);
                /* Crystallize after profile/rival persist — copy live net. */
                if (!game->fight.frozen_rival) {
                    const MdMlp *live = md_rival_live_net();
                    MdFacetArchetype born = md_facet_maybe_crystallize(
                        &game->facets, live, &game->fight, &game->fight.habits, &game->profile);
                    if (born != MD_FACET_NONE) {
                        snprintf(game->menu.whisper, sizeof(game->menu.whisper), "%s",
                                 md_facet_archetype_whisper(born));
                        game->menu.whisper_timer = 5.0f;
                        game->match_over.crystallize_glyph = 2.6f;
                        md_audio_play(MD_SFX_CRYSTALLIZE);
                        if (game->facets.first_crack && !game->profile.remembers_first_crack) {
                            game->profile.remembers_first_crack = true;
                            md_profile_save(&game->profile);
                        }
                    }
                }
            }
            /* Tutorial bout complete (or was active) — don't carry tips into rematch. */
            if (game->fight.tutorial_active) {
                game->fight.tutorial_active = false;
                game->fight.tutorial_step = 0;
                game->fight.tutorial_tip_timer = 0.0f;
            }
            game->fight.player_legend = (int)md_profile_legend(&game->profile);
            game->fight.rival_awakening = md_rival_awakening();
            game->scene = MD_SCENE_MATCH_OVER;
        }
    }

    /* Scene playlist — unique track per surface; crossfade on change. */
    md_audio_set_music(md_audio_pick_music(game));

    game->tick += 1;
    (void)dt;
}

void md_game_render(const MdGame *game)
{
    md_render_frame(game);
}

void md_game_handle_input(MdGame *game)
{
    if (WindowShouldClose()) {
        game->quit = true;
        return;
    }

    /* Latch combat edges every render frame so fixed-step / hitstop can't drop them. */
    if (game->scene == MD_SCENE_FIGHT || game->scene == MD_SCENE_PAUSE) {
        md_input_gather_combat_edges();
    } else {
        md_input_clear_combat_edges();
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
        if (game->scene == MD_SCENE_CONTROLS) {
            if (md_input_bindings_listening()) {
                md_input_bindings_cancel_rebind();
            } else {
                MdScene ret = game->scene_before_controls;
                if (ret == MD_SCENE_CONTROLS || ret == MD_SCENE_BOOT || ret == MD_SCENE_SETTINGS) {
                    ret = MD_SCENE_MENU;
                }
                game->scene = ret;
            }
            return;
        }
        if (game->scene == MD_SCENE_SETTINGS || game->scene == MD_SCENE_STATS ||
            game->scene == MD_SCENE_CREDITS || game->scene == MD_SCENE_TRIALS ||
            game->scene == MD_SCENE_RIFT_RUN || game->scene == MD_SCENE_RIFT_DRAFT ||
            game->scene == MD_SCENE_GARAGE) {
            if (game->scene == MD_SCENE_SETTINGS) {
                md_settings_save(&game->settings);
            }
            if (game->scene == MD_SCENE_TRIALS || game->scene == MD_SCENE_RIFT_RUN) {
                md_audio_play(MD_SFX_UI_MOVE);
                md_menu_init(game);
                return;
            }
            if (game->scene == MD_SCENE_RIFT_DRAFT) {
                md_audio_play(MD_SFX_UI_MOVE);
                md_riftrun_abort_to_hub(game);
                md_menu_init(game);
                return;
            }
            if (game->scene == MD_SCENE_GARAGE) {
                md_audio_play(MD_SFX_UI_MOVE);
                game->riftrun.pending_armory = false;
                md_riftrun_ui_open(game);
                return;
            }
            MdScene ret = game->scene_before_controls;
            if (ret == MD_SCENE_SETTINGS || ret == MD_SCENE_STATS || ret == MD_SCENE_BOOT ||
                ret == MD_SCENE_CREDITS || ret == MD_SCENE_TRIALS || ret == MD_SCENE_RIFT_RUN ||
                ret == MD_SCENE_RIFT_DRAFT || ret == MD_SCENE_GARAGE) {
                ret = MD_SCENE_MENU;
            }
            game->scene = ret;
            return;
        }
        if (game->scene == MD_SCENE_PAUSE) {
            if (game->pause.show_moves) {
                game->pause.show_moves = false;
            } else {
                game->scene = MD_SCENE_FIGHT;
            }
            return;
        }
        if (game->scene == MD_SCENE_FIGHT) {
            MdPresentPhase phase = game->fight.present.phase;
            /* Tutorial: Esc during stare skips the lesson and enters the bout. */
            if (game->fight.tutorial_active &&
                (phase == MD_PRESENT_STAREDOWN || phase == MD_PRESENT_REFORM)) {
                game->fight.tutorial_active = false;
                game->fight.tutorial_step = 0;
                game->fight.tutorial_tip_timer = 0.0f;
                game->profile.tutorial_done = true;
                md_profile_save(&game->profile);
                md_present_request_skip(&game->fight.present);
                return;
            }
            md_pause_open(game);
            return;
        }
        if (game->scene == MD_SCENE_WEAPON_SELECT || game->scene == MD_SCENE_GARAGE ||
            game->scene == MD_SCENE_ARENA_SELECT ||
            game->scene == MD_SCENE_MATCH_OVER) {
            md_rival_set_frozen(false);
            game->fight.frozen_rival = false;
            game->fight.practice_mode = false;
            game->fight.practice_infinite_hp = false;
            game->fight.practice_drill = MD_DRILL_OFF;
            game->fight.tutorial_active = false;
            if (game->riftrun.pending_armory || game->scene == MD_SCENE_GARAGE) {
                game->riftrun.pending_armory = false;
                md_riftrun_ui_open(game);
                return;
            }
            if (game->riftrun.active && !game->riftrun.ended) {
                md_riftrun_abort_to_hub(game);
            }
            md_menu_init(game);
            return;
        }
        if (game->scene == MD_SCENE_MENU || game->scene == MD_SCENE_BOOT) {
            game->quit = true;
            return;
        }
        game->quit = true;
        return;
    }

    if (IsKeyPressed(KEY_M)) {
        md_audio_set_muted(!md_audio_is_muted());
    }

    if (game->scene != MD_SCENE_CONTROLS && game->scene != MD_SCENE_FIGHT &&
        game->scene != MD_SCENE_PAUSE && game->scene != MD_SCENE_BOOT &&
        game->scene != MD_SCENE_SETTINGS &&
        (IsKeyPressed(KEY_C) ||
         (md_input_gamepad_connected() &&
          IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_LEFT)))) {
        md_controls_open(game);
        return;
    }

    switch (game->scene) {
    case MD_SCENE_BOOT:
    case MD_SCENE_MENU:
        md_menu_update(game);
        break;

    case MD_SCENE_WEAPON_SELECT:
        md_weapon_select_update(game);
        if (!game->riftrun.pending_armory &&
            (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE) ||
             (md_input_gamepad_connected() &&
              IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT)))) {
            md_rival_shatter();
            game->fight.rival_awakening = 0;
        }
        break;

    case MD_SCENE_GARAGE:
        md_garage_update(game);
        break;

    case MD_SCENE_ARENA_SELECT:
        md_arena_select_update(game);
        break;

    case MD_SCENE_CONTROLS:
        md_controls_update(game);
        break;

    case MD_SCENE_SETTINGS:
        md_settings_ui_update(game);
        break;

    case MD_SCENE_STATS:
        md_stats_update(game);
        break;

    case MD_SCENE_TRIALS:
        md_trials_ui_update(game);
        break;

    case MD_SCENE_RIFT_RUN:
        md_riftrun_ui_update(game);
        break;

    case MD_SCENE_RIFT_DRAFT:
        md_riftrun_draft_update(game);
        break;

    case MD_SCENE_CREDITS:
        md_credits_update(game);
        break;

    case MD_SCENE_PAUSE:
        md_pause_update(game);
        break;

    case MD_SCENE_FIGHT: {
        MdPresentPhase phase = game->fight.present.phase;
        if ((phase == MD_PRESENT_STAREDOWN || phase == MD_PRESENT_REFORM) &&
            md_input_menu_confirm()) {
            /* Confirm during tutorial stare = skip lesson and fight. */
            if (game->fight.tutorial_active && phase == MD_PRESENT_STAREDOWN) {
                game->fight.tutorial_active = false;
                game->fight.tutorial_step = 0;
                game->fight.tutorial_tip_timer = 0.0f;
                game->profile.tutorial_done = true;
                md_profile_save(&game->profile);
            }
            md_present_request_skip(&game->fight.present);
        }
        if (IsKeyPressed(KEY_R) && game->fight.practice_mode) {
            md_fight_reset_round(&game->fight);
            md_game_sync_selected_weapon(game);
        }
        if (game->fight.practice_mode && IsKeyPressed(KEY_I)) {
            game->fight.practice_infinite_hp = !game->fight.practice_infinite_hp;
            md_audio_play(MD_SFX_UI_MOVE);
        }
        if (game->fight.practice_mode &&
            (IsKeyPressed(KEY_O) ||
             (IsGamepadAvailable(0) &&
              IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_LEFT)))) {
            game->fight.practice_drill =
                (game->fight.practice_drill + 1) % MD_DRILL_COUNT;
            md_audio_play(MD_SFX_UI_MOVE);
        }
        break;
    }

    case MD_SCENE_MATCH_OVER: {
        if (game->match_over.crystallize_glyph > 0.0f) {
            game->match_over.crystallize_glyph -= GetFrameTime();
            if (game->match_over.crystallize_glyph < 0.0f) {
                game->match_over.crystallize_glyph = 0.0f;
            }
        }

        const bool fusion_run = game->fight.fusion_active;
        const bool fusion_next = fusion_run &&
                                 (game->fight.fusion_index + 1) < game->fight.fusion_len;
        const bool rift_active = game->riftrun.active && !game->riftrun.ended;
        const bool rift_ended = game->riftrun.ended;
        const bool rift_draft = game->riftrun.awaiting_draft;
        const bool rift_mode = rift_active || rift_ended || game->fight.rift_run_active ||
                               game->fight.ghost_rematch;
        const bool past_ok = !game->fight.practice_mode && md_rival_has_snapshot();

        /* Mode-filtered action list — only reachable choices. */
        MdMatchOverAction opts[MD_MATCH_OVER_COUNT];
        int opt_n = 0;
        if (rift_mode) {
            if (rift_draft) {
                opts[opt_n++] = MD_MATCH_OVER_RIFT_DRAFT;
            } else if (rift_active && !rift_ended) {
                opts[opt_n++] = MD_MATCH_OVER_RIFT_NEXT;
            }
            if (rift_active && !rift_ended) {
                opts[opt_n++] = MD_MATCH_OVER_RIFT_GIVE_UP;
            }
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        } else if (fusion_run) {
            if (fusion_next) {
                opts[opt_n++] = MD_MATCH_OVER_FUSION_NEXT;
            }
            opts[opt_n++] = MD_MATCH_OVER_REMATCH;
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        } else {
            opts[opt_n++] = MD_MATCH_OVER_REMATCH;
            opts[opt_n++] = MD_MATCH_OVER_SWAP_ARMS;
            if (past_ok) {
                opts[opt_n++] = MD_MATCH_OVER_PAST_SELF;
            }
            opts[opt_n++] = MD_MATCH_OVER_CHANGE_ARM;
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        }
        if (opt_n < 1) {
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        }

        /* Keep cursor on a valid option index into opts[]. */
        int opt_i = 0;
        for (int i = 0; i < opt_n; ++i) {
            if ((int)opts[i] == game->match_over.cursor) {
                opt_i = i;
                break;
            }
            if (i == opt_n - 1) {
                game->match_over.cursor = (int)opts[0];
                opt_i = 0;
            }
        }

        if (md_input_menu_navigate(&opt_i, opt_n, 1)) {
            game->match_over.cursor = (int)opts[opt_i];
            md_audio_play(MD_SFX_UI_MOVE);
        }

        if (md_input_menu_confirm() || IsKeyPressed(KEY_ENTER) ||
            (IsKeyPressed(KEY_R) && !rift_mode && !fusion_run)) {
            MdMatchOverAction act = (MdMatchOverAction)game->match_over.cursor;
            if (IsKeyPressed(KEY_R) && !IsKeyPressed(KEY_ENTER) && !rift_mode && !fusion_run) {
                act = MD_MATCH_OVER_REMATCH;
            }
            bool allowed = false;
            for (int i = 0; i < opt_n; ++i) {
                if (opts[i] == act) {
                    allowed = true;
                    break;
                }
            }
            if (!allowed) {
                break;
            }
            md_audio_play(MD_SFX_UI_CONFIRM);
            switch (act) {
            case MD_MATCH_OVER_REMATCH:
                md_game_begin_rematch(game, false, false);
                break;
            case MD_MATCH_OVER_SWAP_ARMS:
                md_game_begin_rematch(game, true, false);
                break;
            case MD_MATCH_OVER_PAST_SELF:
                md_game_begin_rematch(game, false, true);
                break;
            case MD_MATCH_OVER_CHANGE_ARM:
                md_rival_set_frozen(false);
                game->fight.frozen_rival = false;
                md_weapon_select_init(game);
                game->scene = MD_SCENE_WEAPON_SELECT;
                break;
            case MD_MATCH_OVER_HUB:
                md_rival_set_frozen(false);
                game->fight.frozen_rival = false;
                game->fight.practice_mode = false;
                game->fight.practice_infinite_hp = false;
                game->fight.practice_drill = MD_DRILL_OFF;
                game->fight.tutorial_active = false;
                md_rival_end_facet();
                md_game_clear_fusion(game);
                if (game->riftrun.active || game->riftrun.awaiting_draft) {
                    md_riftrun_abort_to_hub(game);
                }
                game->riftrun.ended = false;
                game->fight.facet_duel = false;
                game->fight.facet_slot = -1;
                game->fight.facet_arch = (int)MD_FACET_NONE;
                md_menu_init(game);
                break;
            case MD_MATCH_OVER_FUSION_NEXT:
                if (!md_game_fusion_advance(game)) {
                    md_game_clear_fusion(game);
                    md_menu_init(game);
                }
                break;
            case MD_MATCH_OVER_RIFT_DRAFT:
                game->riftrun.draft_cursor = 0;
                game->scene = MD_SCENE_RIFT_DRAFT;
                break;
            case MD_MATCH_OVER_RIFT_NEXT:
                if (!md_riftrun_advance_node(game)) {
                    md_menu_init(game);
                }
                break;
            case MD_MATCH_OVER_RIFT_GIVE_UP:
                md_riftrun_abort_to_hub(game);
                md_menu_init(game);
                break;
            default:
                break;
            }
            break;
        }

        /* Legacy hotkeys — only when not in Rift/Fusion gauntlet modes. */
        if (IsKeyPressed(KEY_H) || md_input_menu_back()) {
            md_audio_play(MD_SFX_UI_MOVE);
            md_rival_set_frozen(false);
            game->fight.frozen_rival = false;
            game->fight.practice_mode = false;
            game->fight.practice_infinite_hp = false;
            game->fight.practice_drill = MD_DRILL_OFF;
            game->fight.tutorial_active = false;
            md_rival_end_facet();
            md_game_clear_fusion(game);
            if (game->riftrun.active || game->riftrun.awaiting_draft || game->riftrun.ended) {
                if (game->riftrun.active && !game->riftrun.ended) {
                    md_riftrun_abort_to_hub(game);
                }
                game->riftrun.ended = false;
            }
            game->fight.facet_duel = false;
            md_menu_init(game);
        } else if (!rift_mode && !fusion_run) {
            if (IsKeyPressed(KEY_F) && past_ok) {
                md_audio_play(MD_SFX_UI_CONFIRM);
                md_game_begin_rematch(game, false, true);
            } else if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_TAB)) {
                md_audio_play(MD_SFX_UI_CONFIRM);
                md_rival_set_frozen(false);
                game->fight.frozen_rival = false;
                md_weapon_select_init(game);
                game->scene = MD_SCENE_WEAPON_SELECT;
            } else if (IsKeyPressed(KEY_S)) {
                md_audio_play(MD_SFX_UI_CONFIRM);
                md_game_begin_rematch(game, true, false);
            }
        }
        break;
    }

    default:
        break;
    }
}
