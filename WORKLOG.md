# Work Log — Mirror Duel

Append dated entries as work lands. Newest last within a day block. Prefer short,
concrete bullets: what changed, why, how it was verified.

> Branch `improvements` diverged from `main` @ `757d933` (**1.2.1** "Rift Run").
> Upstream history (`origin/main` = 1.4.0 Redline Sector) intentionally left behind.

---

## 2026-08-21

- Restored local state to 1.2.1 (`757d933`); created `improvements` divergence branch.
- Verified setup: `make` green (vendored raylib 5.5), `make test` green (obs selftest).
- **Visual overhaul started.** Baseline findings: fully immediate-mode single-pass
  renderer — no MSAA, no render targets, no shaders; flat-shaded primitive geometry;
  alpha-blended energy FX; heavy dark gradients will band without dithering.
- Plan: (1) post-FX pipeline — scene to offscreen target, bright-pass bloom,
  ACES-ish tonemap, vignette, subtle chromatic aberration, animated grain/dither;
  accessibility-aware (`reduce_flash` scales effects). (2) MSAA 4x + VSync.
  (3) Additive blending for energy VFX. (4) Deck sheen disks against flat tops.

- **Post-FX shipped** (`src/render/post.c/h`, embedded GLSL 330): scene renders to an
  offscreen target -> half-res bright-pass + dual gaussian ping-pong -> composite
  (exposure/ACES tonemap, vignette, radial CA, animated grain/dither).
  `reduce_flash` accessibility flag scales CA/bloom/grain. Shader failure degrades
  to direct immediate-mode rendering. MSAA 4x + VSync enabled at boot (`main.c`).
- **UI pulled out of the grade**: frame is now begin(scene) -> world + veils ->
  `md_post_present` -> crisp UI on backbuffer -> finish. Bloom/CA no longer smear
  menus/HUD (was blowing out titles and corner hints into mush).
- **Additive energy VFX**: combat events, live projectiles, telegraphs, auras,
  mastery idle now draw under `BLEND_ADDITIVE`; overlapping glows sum to hot cores,
  tonemapper keeps range.
- **Deck sheen** (`arena.c`): stacked alpha disks lift Classic/Cage deck centers;
  Crown/Moats inherit via shared disk draw.
- **UI text kit** (`src/render/ui.c/h`): `md_ui_text` drop-in DrawText replacement
  with soft dark shadow; applied across all 11 screen files (~190 callsites) via
  ast-grep codemod.
- **Dev hook**: `MD_BOOT_SCENE=fight|weapon_select|arena_select|menu` env override
  in `md_game_init` for screenshots/automated visual checks.
- **Verified visually** (XWayland captures): Hub brand/menu crisp w/ intact glow
  echo; weapon-select title no longer blooms out; fight HUD, controls hints,
  match-over card all legible; reform VFX reads hot-additive; vignette+grain kill
  dark-gradient banding. `make` + `make test` green throughout.
- **UI pass (after feedback "ui could use a lot more work"):** split frame into
  graded-scene / crisp-UI layers — `md_post_frame_end` replaced by
  `md_post_present` + `md_post_frame_finish`; menus, HUD, weapon/arena select,
  trials, settings, pause now render *after* the composite, so bloom/CA/grain no
  longer smear text (was blowing out "CHOOSE YOUR ARM" and corner hints).
  Arena veil stays in the scene target so the vignette still covers it.
- **Text kit** (`src/render/ui.c/h`): `md_ui_text` drop-in shadowed DrawText;
  applied to all ~190 screen-text callsites across 11 files via ast-grep codemod.
  Brand glow-echo layers kept intact (verified on Hub + Credits).
- Note: environment `sed` is a limited 0.1.1 build — multi-file `-i` only applies
  its first argument; loop per-file instead. Cost us one confusing round-trip.
- Verified: Hub, weapon select, fight, match-over screens captured via
  XWayland (`import` + `xdotool`); text crisp everywhere, world still graded.
  Dev hook `MD_BOOT_SCENE=fight|weapon_select|arena_select|menu` added in
  `md_game_init` for repeatable captures. `make` + `make test` green.
- **Font swap (user: "still don't like the current font"):** retired raylib's
  default bitmap font. Mined **Allerta Stencil** (display, sizes >= 26) +
  **IBM Plex Mono Regular** (body) from our own `backup/afteraction-ui-1.4.0`
  branch — the Redline kit's faces; OFL licenses shipped in `assets/fonts/`.
  TTFs embedded as `src/render/fontdata.h`; atlases baked lazily per exact
  size (no scaling blur). `md_ui_measure` codemod'd across 11 files (124
  sites) so centering matches the new metrics. Gotcha: env `sed` is 0.1.1 —
  multi-file `-i` only persists its first arg (loop per file).
- **"Random blue face" on the Hub explained + fixed:** it is the Portrait
  Wall — each owned facet renders as a mercury mask (face with eye voids).
  One facet owned -> one unlabeled face popping at full alpha (it ignored the
  hub fade-in). Now masks fade with `hub_a` and the invited mask carries its
  title ("The Rush") beneath, matching the Face Facet invite row.
- Verified: Hub capture shows labeled mask; weapon-select/fight show Stencil
  display + Plex Mono body, crisp. `make` clean, `make test` green.
- **P14 wave shipped** (5 parallel agents + lead integration):
  Mind Games feint/parry/wall-splat; Eclipse Well pit #7; Living Floor
  mid-match tear (Classic hole / Crown widen); terrain zones (slick/vent);
  Arena Seasons palettes; Daily Mirror modifiers + streaks; Wager the Edge;
  nemesis tracking + per-arena tallies; Style Exchange share codes
  (base64 rival export/import via Chronicle E/I); KO orbit cam; impact-reactive
  grade impulse; font warmup; Silence Round hush; Letter from Tomorrow;
  photo freeze (F12); settings rows (Screen grade sliders, Season, Living Floor).
  Note: Teach/Break drills already existed at 1.2.1 (`practice_drill`) — not rebuilt.
- **Black-world bug fixed:** post-present set uniforms but never blitted the
  scene target to the backbuffer (dropped during agent refactor). Restored
  `SetShaderValueTexture(textureBloom)` + fullscreen `md_post_blit`. Symptom was
  "world simulates, viewer black" on every scene; hub shots earlier had masked it
  because they were taken before the regression landed.
- **Z-fighting fixed:** stacked ground decals (deck sheen, well glows, spawn pad
  rings, moat accents, zone markers, tear flash, eclipse lip) fought the deck at
  millimetre offsets. All now draw in a depth-test-disabled pass immediately after
  their host surface (`md_arena_decals_begin/end` + batch flushes).
- **Build system:** `-MMD` header deps landed; `-include $(DEP)` before `all:`
  made the first `.d` file's object the default goal ("game.o up to date" /
  vanishing binary mystery). Fixed with explicit `.DEFAULT_GOAL := all`.
  `compile_commands` target added for clangd (kills false raylib diagnostics).
- **Profile loader bugs fixed** (found by new selftest): `apex_beaten` never
  assigned on load; `facet_wins` key written but not parsed (desynced all later
  array keys). Selftest extended for legacy-save tolerance.
- Verified: `make` clean, `make test` green (nn/obs/profile), live captures of
  hub (fonts, daily tag, labeled mask), weapon select (wager hint), fight (world
  restored, decals layered, reform banner crisp). Nothing committed yet.
