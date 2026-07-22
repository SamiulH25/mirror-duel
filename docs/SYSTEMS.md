# Mirror Duel: Redline Sector — Systems Reference

> Living inventory of every major system as of **1.4.0 / Redline Sector**.  
> Companion docs: [ISSUES_AND_VISION_GAPS.md](ISSUES_AND_VISION_GAPS.md) · [RIFT_FRAMES.md](RIFT_FRAMES.md) · [LORE_WORLD.md](LORE_WORLD.md) · [RF_PHASES.md](RF_PHASES.md)

**Stack:** C11 · raylib 5.5 · hand-rolled MLP · no engine · no PyTorch  
**Binary / package name:** `mirror_duel` / Mirror Duel  
**Product framing:** Descent-first mech loadout roguelike (Bay 7 brief shell)

**Hard lore rule:** Player-facing copy never says neural net / AI / ML. Use **imprint**, **echo**, **draft**, **fidelity**, **pattern match**.

---

## 1. Architecture overview

```
src/main.c
  └─ MdGame (types.h)
       ├─ scene router          core/game.c
       ├─ parts / loadout          parts/, loadout/
       ├─ fight sim             fight/, weapons/, arena/
       ├─ rival / imprint       rival/, nn/
       ├─ Descent (Rift Run)    riftrun/
       ├─ meta                  core/profile.c, mastery, facet, trial
       ├─ render / UI           render/
       └─ audio                 audio/
```

| Layer | Owns | Key entry |
|-------|------|-----------|
| **Core** | Scenes, tick, profile, settings, version | `src/core/` |
| **Parts** | Canonical part catalog, slots, leg types | `src/parts/` |
| **Loadout** | `MdMechLoadout`, derived stats, validation, migration | `src/loadout/` |
| **Fight** | Movement, combat, input, aim, loadout apply | `src/fight/` |
| **Weapons** | Attack defs, hardpoint kits | `src/weapons/` |
| **Arena** | Floor kinds, collision, pit defs | `src/arena/` |
| **Imprint** | MLP rival, obs, run-brain | `src/rival/`, `src/nn/` |
| **Descent** | Nodes, drafts, loadout, ghosts | `src/riftrun/` |
| **Meta** | Facets, trials, mastery | `src/facet/`, `src/trial/`, `src/core/mastery.c` |
| **Shell** | 3D draw, HUD, menus, VFX | `src/render/` |
| **Audio** | Music playlist + SFX | `src/audio/` |

Fixed update at **60 Hz** (`MD_TICK_HZ`). Render is immediate-mode raylib (cubes / cylinders / text — no mesh assets yet).

---

## 2. Core loop & scenes

**Files:** `src/core/game.c`, `src/core/types.h`, `src/main.c`

### Scenes (`MdScene`)

| Scene | Role |
|-------|------|
| `BOOT` | Short brand splash → menu |
| `MENU` | **Bay 7** brief (Descent-first hub) |
| `WEAPON_SELECT` | Legacy four-weapon armory (gym / trials) |
| `GARAGE` | Modular Frame Assembly — Bay 7 + Descent armory |
| `ARENA_SELECT` | Pit pick (gym / non-Descent paths) |
| `FIGHT` | Live bout |
| `MATCH_OVER` | Results + next actions |
| `CONTROLS` | Remappable binds |
| `SETTINGS` | Volumes, display, reduce flash |
| `PAUSE` | Soft pause over fight |
| `STATS` | Chronicle / profile inspect (deferred from primary nav) |
| `TRIALS` | Structured challenges (deferred) |
| `RIFT_RUN` | Descent lobby / continue / ghosts |
| `RIFT_DRAFT` | Field Strip / Bay Blacksite drafts |
| `CREDITS` | Credits |

### Bay 7 primary nav (RF6)

Default verb: **Descent**. Primary rows: Descent → Imprint Scar (invite) → Purge Echo Line → Settings → Controls → Credits → Quit.

**Deferred from primary nav (code kept):** Duel, Past Self, Facets/Fusion, Trials, Practice, Chronicle.

### Match-over actions (`MdMatchOverAction`)

Rematch · Swap Arms · Past Self · Change Arm · Hub · Fusion Next · **Rift Draft** · **Rift Next** · Give Up.

---

## 3. Fight simulation

**Files:** `src/fight/fight.c`, `combat.c`, `input.c`, `aim.c` · headers in `src/fight/`

### Fighters (`MdFighter`)

Two slots: `MD_FIGHTER_PLAYER`, `MD_FIGHTER_RIVAL`. Each has position/velocity, facing yaw, HP, radius, weapon, attack state, dash/block timers, finisher meter, Hard-Swap state, team flag (`ember_team` = hot-trace).

### Movement

- Twin-stick / WASD + mouse aim (and gamepad sticks).
- Acceleration / friction model (not instant velocity):
  - Max speed ~8; `MD_ACCEL = 44`, `MD_FRICTION = 26` (tightened from 30/16 to reduce “slidey” feel)
  - Dash ~22 for ~0.2s / ~0.7s CD; crawl ~0.28 during attack recovery windows
  - Extra friction near rim and when overspeed (post-dash dump)
- Move while attacking: allowed with reduced mobility (slow gain).

### Combat phases

Attacks cycle **startup → active → recovery** (bow heavy uses **charge**). Kinds: light · heavy · finisher. Hitboxes are arc / radius / projectile / AoE depending on weapon.

**Finisher meter** (`MD_FINISHER_METER_MAX = 100`) fills on hit/block; spends for finishers.

**Block** reduces damage (strength from weapon def). **Hitstun / hitstop / camera shake** feed present + VFX.

### Round / match structure

- Runtime `fight.rounds_to_win` (default constant is 3 = first-to-3 / best-of-5 historically).
- **Descent default:** first-to-2 (**Bo3**), except special LAWs (Contact Clock, Twin Vein → Bo1).
- Round end → reform / banner present beats → next round or match over.
- Loss conditions: HP to 0, rim-out (if lethal), Lip Law timer, sudden-death clock, shared HP drain, etc.

### Hard-Swap (Descent dual-arm)

| Constant | Value | Meaning |
|----------|-------|---------|
| Open duration | 0.55s | Frame open — crawl, no fire/block/dash |
| Vuln | ×1.40 | Extra damage taken while open |
| Meter cost | 22 | On commit |
| Cool | 1.6s | After commit |
| Cancel cool | 0.5s | Second press while open |

Default **Split Load:** Blades↔Shield or Bow↔Glaive on L/R hardpoints. Aim/fire map to **active** hardpoint. Bind: `Q` / pad Y (`MD_BTN_HARD_SWAP`).

### Input & aim

- Remappable: Dash, Light, Heavy, Block, Finisher (+ Hard-Swap where wired).
- Persist: `saves/controls.cfg`.
- Mouse + both sticks supported in parallel.
- Aim snap / assist tuned separately for Descent fairness.

---

## 4. Modular mech loadout (1.4)

**Files:** `src/parts/`, `src/loadout/`, `src/fight/fight_loadout.c`, `src/loadout/loadout_profile.c`

### Build slots (`MdPartSlot` — 10 hardpoints)

| Slot | Role |
|------|------|
| Head | Optics / scanner |
| Core | Light / Mid / Heavy chassis class |
| Arms | Handling rails, recoil, block factor, load limit |
| Legs | Biped · reverse-joint · quadruped · tank |
| Generator | EN capacity / output |
| Booster | Dash thrust / EN cost |
| FCS | Fire control; Heat Sink starts contacts at 40% finisher meter |
| Left Weapon | Mounted weapon (9 archetypes) |
| Right Weapon | Second hardpoint — Hard-Swap |
| Support | Radar, reform, cooling, ammo, reactive plating |

### Derived stats (`MdDerivedStats`)

AP, defense, stability, mass vs load limit, EN capacity/output/recharge vs EN load, move/accel/friction/turn, dash speed/CD, boost thrust/cost/recovery, weapon handling, block factor, frame class, leg type.

Validation rejects overload, EN deficit, mount mismatch, and invalid split loads. `md_loadout_from_legacy` migrates old frame / hp_l / hp_r / systems saves.

### Garage & blueprints

- **Garage** (`MD_SCENE_GARAGE`, `src/render/garage.c`): pre-run assembly from owned blueprints; live 3D preview; cannot confirm invalid builds.
- **Blueprints** persist in `saves/profile.md` (`profile_v 2+`). Starter kit grants all four leg architectures and the original four weapon pairs.
- **Field Strip** (odd-node Descent wins): run-scoped **salvage** — temporary part swap until clear, loss, or abort.
- **Blueprint filing** (after full clear): exactly **one** unowned salvaged part may be filed; resume cannot duplicate (owned parts filtered out).

### EN economy

Dash/boost draws from `en_current`; recharge pauses briefly after spend. Normal attacks remain usable when depleted.

---

## 5. Weapons

**Files:** `src/weapons/weapons.c`, `weapons.h` · linked from `src/parts/parts.c`

| Id | Name | Role |
|----|------|------|
| 0 | Ember Blades | Close pressure melee |
| 1 | Rift Glaive | Reach / sweep |
| 2 | Cinder Bow | Projectiles; charge heavy |
| 3 | Mercury Shield | Block / bash |
| 4 | Pile Driver | Heavy melee |
| 5 | Autocannon | Sustained ballistic |
| 6 | Scattergun | Close ballistic burst |
| 7 | Micro-Missile | Explosive racks |
| 8 | Arc Emitter | Energy polearm |

Arms provide handling; weapons mount independently on L/R hardpoints. Rival obs maps all nine into four reach archetypes — **obs stays 42-dim** (`MD_NN_INPUT`); weight migration not required.

---

## 6. Arenas & collision

**Files:** `src/arena/*`, `src/render/arena.c`

### Pit IDs (`MdArenaId`)

| Id | Name (UI) | Floor | Rim lethal? |
|----|-----------|-------|-------------|
| Classic | **Bay Pad** | `WALLED_DISK` | **No** (Descent default solid) |
| Cage | Iron Cage | walled / bars | typically no fall |
| Hollow Crown | wells in disk | `DISK_HOLE` | holes + optional rim |
| Spire Walk | bridges | `BRIDGES` | void elsewhere |
| Twin Moats | paired wells | `DISK_HOLE` | yes wells |
| Shard Garden | bridges | `BRIDGES` | void elsewhere |

### Floor kinds (`MdArenaFloorKind`)

- `DISK` — walk inside radius; rim may kill  
- `DISK_HOLE` — disk minus circular wells  
- `WALLED_DISK` — clamp at rim; usually non-lethal  
- `BRIDGES` — walkable bridges + spawn pads only  

Collision: `arena_collision.c` (walls, holes, bridges, rim). Draw: `render/arena.c` (deck, cracks, bars, void motes, Descent floor skins by node band).

**Open Fault** (`MD_MUT_R_OPEN_FAULT`): rare challenge that forces void-span pits (bridges/wells). Solid pads are the default; Lip Law gated off solid floors.

---

## 7. Imprint rival (MLP)

**Files:** `src/rival/rival.c`, `obs.c` · `src/nn/mlp.c`

### What it is (engineering)

A small multilayer perceptron outputs an `MdIntent`. Blended with a **scripted fallback** via `policy_trust`. Player intents are recorded as demos; imitation SGD runs between rounds.

### What players see

**Cold-copy contacts** that rhyme your habits deeper in the Descent. Never “the AI learned.”

### Modes

| Mode | Behavior |
|------|----------|
| Live rival | Persistent weights `saves/rival_v2.mdweights` |
| Past Self | Frozen snapshot; no train |
| Facet duel | Separate policy slot; doesn’t clobber snapshot |
| **Run-brain** | Isolated Descent brain; seed per run; ghost weights on file |
| Shatter / Purge | Wipe live + snapshot; scars/ghosts remain |

### MLP / obs (engineering detail)

- Architecture: **42 → 64 → 64** ReLU (unchanged in 1.4 — weapon archetype bands absorb catalog growth)
- Save magic `MDR1`; snapshot path `saves/rival_snapshot.mdweights`
- Obs includes relative kinematics, HP, dash/meter/block, range bands, attack phases, weapon one-hot, incoming projectile, **Hard-Swap open + active hardpoint**
- Decide = scripted floor blended with policy; trust rises with samples/accuracy; Descent caps fairness (trust / aim snap)
- Awakening titles (code): MERCURY → HOLLOW → ECHO → APEX

### Descent fidelity ladder (RF4)

| Act | Nodes | Feel |
|-----|-------|------|
| I | 1–3 | Sortie Contacts — damp learn, wrong kits |
| II | 4–6 | Pattern match / imprint bleed |
| III | 7–8 | Callsign + silhouette converge |
| Prime | 9 | Max fidelity; **equal-weight canonical loadout** (same derived stats, EN, arms, both weapons, support) |

Awakening stages 0–3 affect visuals/trust. Obs features include Hard-Swap / open-frame for panic-swap learning.

---

## 8. Descent (Rift Run)

**Files:** `src/riftrun/riftrun.c`, `riftrun.h` · UI `render/riftrun_ui.c`

Headline mode: **9-node** shaft from Bay 7.

### Loop

1. Bay 7 → Descent → **Garage** (validated saved build)  
2. Contact fight (Bo3 default)  
3. Clear → **Field Strip** (odd) or Bay Blacksite (even)  
4. Nodes 7–8 converge / draft tease  
5. Node 9 **Prime Draft** (canonical loadout + habits)  
6. After clear → optional **blueprint filing** (one salvage) → ghost filing → Bay 7  

Loss / Abort clears `saves/riftrun/active.md` and **drops all salvage** (no blueprint grant). Ghost rematch never grants ownership.

### Loadout (`MdMechLoadout` on `MdRiftRunState`)

| Layer | Contents |
|-------|----------|
| **Canonical slots** | Head, Core, Arms, Legs, Generator, Booster, FCS, L/R weapons, Support |
| **Legacy mirror** | `frame`, `hardpoint[]`, `systems_mask` synced for saves/HUD |
| **Blacksite** | Mutation stack (LAWs / KITs / IMPRINTs) |

Field Strip offers structured `MdPartOffer` cards (slot, before/after stats, invalid reason). Act gates advanced part unlock cadence.

### Mutations (`MdMutationId`)

**RULE / LAW:** Containment, Lip Law, Open Hands, Twin Vein, Contact Clock, Fuse, Glass, Rooted, **Open Fault**  
**KIT:** Split Arms, Mirror Trade, Heavy Law, Needle Law, Claimed Floor, Mercury Choice  
**RIVAL / IMPRINT:** Echo Flood, Silence, Theft, Awaken Spike, Muscle Memory  
**BOON / SYSTEMS (legacy migrate):** Reform Pack, Boost Coil, Heat Sink, Radar Sweep  

Kinds rotate by draft screen; season bans rotate with `clears % 3`. `next_only` mods apply to the following contact then clear.

### Per-node challenges

`md_riftrun_roll_node_challenge` rolls Act-appropriate LAW challenges onto contacts (randomized environments / rules). HUD can show challenge name under pit label.

### Ghosts

Cleared / dead runs file to `saves/riftrun/ghosts/` (weights + loadout). Bay 7 dogtag wall / Echo Copy rematch restores kit + brain. Titles from mutation path / sortie name.

---

## 9. Trials

**Files:** `src/trial/trial.c` · UI `render/trials_ui.c` · save `saves/trials.md`

| Trial | Arena | Rule (player-facing) |
|-------|-------|----------------------|
| Rim Law | Classic | Ring-out only |
| Cage Heat | Cage | KO race (first to 2) |
| Crown Control | Hollow Crown | Well fatal |
| Spire Dare | Spire | Win without player fall |
| Mirror Hands | Classic | Bow vs Blades asymmetric |

Separate from live Descent learning / legend path. **Deferred from Bay 7 primary nav**; handlers remain.

---

## 10. Facets & Fusion

**Files:** `src/facet/facet.c` · `saves/facets/index.md` + `slot_N.mdweights` (max 5)

Crystallized habit-masks from live rival + match habits. Archetypes map to UI mounts (Rush, Camp, Panic-Swap/Edge, Wall, Bow/Long Arm, Apex Scar, Hollow Echo). Face Facet = invite duel vs one policy. Facet Fusion = sequential gauntlet (needs ≥2). Lore skin: **Imprint Scars**. Invite-only on Bay 7 (`[` / `]` cycle). Purge Echo Line keeps scars.

---

## 11. Mastery

**Files:** `src/core/mastery.c`

Per-weapon mastery tier from profile stats. Feeds idle VFX / subtle presentation — not a power shop.

---

## 12. Profile & progression

**Files:** `src/core/profile.c` · save `saves/profile.md` (`profile_v 2`)

Tracks wins, weapon favorites, remembers flags, shatter scar, whispers, Descent clears, **blueprint collection**, and **garage loadout** (+ three build presets).

| System | Fiction |
|--------|---------|
| Legend SPARK→INFERNO | Clearance PVT→LT (lore pack) |
| Remembers flags | Hub whispers / twin regard |
| Shatter scar | Bay darkens after Purge Echo Line |
| Chronicle | Stats scene line |

`md_profile_on_match_end` / `md_profile_maybe_whisper` drive diegetic onboarding.

---

## 13. Settings & audio

**Settings:** `src/core/settings.c` · UI `render/settings_ui.c` — volumes, display prefs, reduce flash.

**Audio:** `src/audio/audio.c` — composed playlist (scene/feeling IDs), SFX (hits, radio chirp on whispers, etc.). Unique tracks by context (not one loop forever). Packaging embeds compressed music for AppImage/EXE.

---

## 14. Render, HUD, VFX, camera

**Files:** `src/render/render.c`, `arena.c`, `vfx.c`, `present.c`, `menu.c`, `palette.h`, assorted `*_ui.c`

### Palette (`palette.h`)

| Token | Role |
|-------|------|
| `MD_COL_HOT` / `HOT_HI` | Hot-trace (player) dirty amber / brass |
| `MD_COL_COLD` / `COLD_HI` | Cold-copy gray-green fluorescent |
| Olive / rust / stone / mud / paper / steel / rim | Environment & UI |

**Ban (design):** arcade cyan, lava neon, glowing orbs, capsule+orb fighters.

### 3D presentation

- **Frames:** modular procedural assembly (`src/render/mech_render.c`, `mech_assembly.c`) driven by `MdMechLoadout` — same renderer in combat, Garage, Field Strip preview, ghosts, Prime  
- **Bay 7:** hangar shell + Garage paperwork UI  
- **Arenas:** concrete decks (cube-based after visibility fix), cage bars, wells, bridges  
- **Descent skins:** surplus tape early → clean-room strips late (`rr_descent_node`)

### Camera

Default angled top-down (`MD_CAM_POS_*`, FOVY 42). **Action camera** follows player with interpolation; dash punch zoom; **mass/leg-weighted** landing settle and shake (respects reduce-flash). Present phases bias focus / slow-mo / ring-out cam.

### Present beats (`MdPresentPhase`)

| Phase | Approx | Notes |
|-------|--------|-------|
| Staredown | ~1.55s | Pre-round; skip-mashable |
| Fighting | — | Normal control |
| KO slow-mo | ~1.1s @ 0.22× | Finishing blow |
| Ringout | ~1.4s | Fall into void |
| Reform | ~1.0s | Between-round rival reform |
| Round banner | ~0.6s | KO / RING OUT hold |

Descent KO gets extra zoom/shake. Copy: WEAPONS FREE / FRAME REFORMS / FRAME KO / CONTACT CLOSED.

### HUD

Corner loadout card (frame, arms, ammo/supp, finisher), round pips, pit name, contact/challenge lines, controls footer, Corps whispers. Pause: Abort Sortie language.

### Overlay

Light vignette on fights (`md_arena_draw_overlay`). Hub skips fight vignette so hangar stays readable.

---

## 15. Packaging & version

| Item | Value |
|------|--------|
| Version | `1.4.0` |
| Codename | Redline Sector |
| Linux | AppImage via `make package` (portable glibc) |
| Windows | Cross EXE + zip via `make windows` |
| Saves (AppImage) | `~/.local/share/mirror-duel/saves/` |

**Important:** Prefer local `./mirror_duel` after `make` when iterating visuals — stale AppImages will look “broken” after render fixes.

### Persist paths

| Path | System |
|------|--------|
| `saves/profile.md` | Chronicle / flags |
| `saves/settings.cfg` | Settings |
| `saves/controls.cfg` | Binds |
| `saves/rival_v2.mdweights` | Live rival |
| `saves/rival_snapshot.mdweights` | Past Self |
| `saves/facets/` | Imprint Scars |
| `saves/trials.md` | Trials |
| `saves/riftrun/active.md` | Crash resume |
| `saves/riftrun/ghosts/` | Echo Copies |

### Dual language (code vs UI)

Code often still says Mirror Duel / Rift Run / Facet / Shatter / Ember Legend. UI/docs prefer Descent / Imprint Scar / Purge Echo Line / Hot–Cold / Bay 7. Lore clearance ranks PVT→LT are **not** fully replacing SPARK/APEX in code yet.

### Deferred but still in codebase

Duel / Past Self / Facet Fusion / Trials / Practice / Stats Chronicle on primary nav; Dropped Kit mid-run abandon; heat/weight spreadsheets; player callsign picker; full rebrand away from “Mirror Duel.”

---

## 16. File map (quick)

| Concern | Path |
|---------|------|
| Version | `src/core/version.h` |
| Part catalog | `src/parts/parts.c` |
| Loadout / derive | `src/loadout/loadout.c` |
| Profile blueprints | `src/loadout/loadout_profile.c` |
| Fight loadout apply | `src/fight/fight_loadout.c` |
| Garage UI | `src/render/garage.c` |
| Mech renderer | `src/render/mech_render.c` |
| All shared types | `src/core/types.h` |
| Scene / tick | `src/core/game.c` |
| Movement / rounds | `src/fight/fight.c` |
| Attacks | `src/fight/combat.c` |
| Weapons | `src/weapons/weapons.c` |
| Pit defs | `src/arena/arena_*.c` |
| Descent | `src/riftrun/riftrun.c` |
| Rival | `src/rival/rival.c` |
| MLP | `src/nn/mlp.c` |
| Fight draw | `src/render/render.c` |
| Arena draw | `src/render/arena.c` |
| Palette | `src/render/palette.h` |
| Bay 7 UI | `src/render/menu.c` |

---

## 17. Related design docs

| Doc | Purpose |
|-----|---------|
| [RIFT_FRAMES.md](RIFT_FRAMES.md) | Product north star + mech/clone fantasy |
| [RF_PHASES.md](RF_PHASES.md) | RF0–RF8 phase checklist (sealed) |
| [LORE_WORLD.md](LORE_WORLD.md) | Redline Sector canon pack |
| [LORE_KILN.md](LORE_KILN.md) | Superseded forge tone |
| [ISSUES_AND_VISION_GAPS.md](ISSUES_AND_VISION_GAPS.md) | Known issues + visual gap analysis |
