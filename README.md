# Mirror Duel

Stylish 1v1 arena fighter (Obsidian Rift): ember you vs a mercury rival that learns your habits. C11 + raylib, hand-rolled MLP — no game engine, no PyTorch.

**Version:** `1.5.0` — *Rift Run* (`MD_VERSION_STRING` in `src/core/version.h`).
Downloads: [GitHub Releases](https://github.com/SamiulH25/mirror-duel/releases) — portable Linux AppImage + Windows zip per tag.

See [PLAN.md](PLAN.md) for the design bible (M0–M7), [ROADMAP.md](ROADMAP.md) for post-M7 phases (P8–P13). Ideas scratchpad: [IDEAS.md](IDEAS.md).

## Feature highlights

- **A rival that learns you** — hand-rolled MLP imitates your habits between rounds; Awakening plating shows how far the copy has come
- **Four arms, seven pits** — Blades · Glaive · Bow · Shield across disks, cages, wells, bridges and moats; terrain zones (slick panes, ember vents) bend movement
- **Facets** — strong habits crystallize into fightable past selves (Portrait Wall, invites, Fusion gauntlet)
- **Rift Trials & Weapon Mastery** — structured challenges plus per-arm titles and APEX nicks
- **Rift Hub** — trailer-first menu with daily modifiers, wagers, and a Chronicle that remembers your nemesis
- **Mind Games** — feints and parries as real verbs… which the mirror learns too
- **Modern presentation** — bloom/tonemap/vignette/grain post pipeline, embedded display fonts, MSAA, KO orbit camera, photo freeze


## Requirements (Linux)

- GCC (C11)
- Make
- OpenGL / X11 development libraries (`libgl`, `libx11`, etc.)
- Optional: CMake ≥ 3.16 (Makefile works without it)

Vendored raylib lives in `third_party/raylib`.

## Build with Make (recommended if CMake is missing)

```bash
# First time: clone vendored raylib, then build
make setup
make

./mirror_duel
```

`make clean` removes game objects and cleans raylib.
`make setup` clones raylib 5.5 into `third_party/raylib` if missing.

## Build with CMake

```bash
cmake -S . -B build
cmake --build build
./build/mirror_duel
```

CMake prefers `third_party/raylib` via `add_subdirectory`. If that tree is absent, it falls back to `find_package(raylib)`.

## Release packages

Outputs land under `dist/` (gitignored). From now on, ship **AppImage** (Linux) and **EXE** (Windows).

**Linux AppImage** (portable — built against **glibc 2.35**, runs on Fedora 37+, Ubuntu 22.04+, etc.):
```bash
make package
# → dist/linux/Mirror_Duel-<ver>-x86_64.AppImage
```

Requires Zig under `third_party/toolchains/zig/` for the portable Linux build (fetched once for packaging). Do **not** ship a host `make` binary from rolling distros (CachyOS/Arch) — those need newer glibc than Fedora.

Saves for the AppImage go under `~/.local/share/mirror-duel/saves/` (the image itself is read-only).

**Windows x86_64 EXE (cross-compile):** needs a portable llvm-mingw under `third_party/toolchains/` (also gitignored), then:
```bash
make windows
# → dist/windows/MirrorDuel.exe (+ runtime DLLs + assets)
# → dist/windows/Mirror_Duel-<ver>-windows-x86_64.zip
```

Or step by step: `./scripts/build_windows.sh` then `./scripts/package_dist.sh`.

App icon lives in `assets/` (`icon.png` for the window, `icon.ico` embedded in the Windows exe). Keep `assets/` (and any `.dll`s) next to `MirrorDuel.exe` on Windows.

## Controls

Defaults below. From the **Rift Hub**, weapon select, or Match Over, press **C** / Start to open remapping — rebind Dash, Light, Heavy, Block, and Finisher (WASD / mouse aim / sticks stay fixed). Key, mouse button, and gamepad binds are remapped independently and all work in parallel. **R** resets defaults; Esc / Back returns (prefers the Hub when the prior scene was boot/pause). Binds persist in `saves/controls.cfg`.

### Rift Hub loop (M7)

Cold boot shows a short brand splash, then the **Rift Hub** (`MD_SCENE_MENU`):

| Entry | Action |
|-------|--------|
| **Duel** | Weapon select → pit select → fight |
| **Past Self** | Jump into a frozen snapshot bout (greyed until you’ve finished at least one live match) |
| **Face Facet** | Optional invite to fight a crystallized habit-mask (greyed until you own one). Label reads e.g. **Face The Rush**. Left/Right cycles among owned facets when that row is selected |
| **Facet Fusion** | Gauntlet through owned facets in sequence (needs **2+** facets; greyed until then). Win to advance; lose or leave ends the run |
| **Trials** | Rift Trials list — structured best-of-1 challenges (Rim Law, Cage Heat, …) with clear predicates; separate from live Duel learning |
| **Practice** | Weapon select → pit select → bout with no learning / no chronicle write; Match Over reads **PRACTICE COMPLETE**. In-fight: **I** infinite HP; **O** / View cycles Teach/Break drills |
| **Settings** | Volumes, shake/flash, display, rumble, best-of, HP, round timer |
| **Controls** | Remap binds; Esc returns to Hub |
| **Chronicle** | Quiet local stats (duels, win rate, favorite arm, Legend) |
| **Credits** | Version string + thank-you; Esc / Confirm returns to Hub |
| **Shatter Rival** | Two-step confirm — wipes mercury weights + Past Self; **Ember Legend stays**; **facet scars remain** |
| **Quit** | Leave the game |

**Esc** on the Hub quits. After a duel, Match Over can send you home with **H** / Esc / Back (calls `md_menu_init`, refreshing Legend + Awakening).

Owned **Facets** appear as small mercury masks on the Hub’s left edge (Portrait Wall). Defeated facets look cracked/dimmer; Shatter may scar the wall but never erases it. Facing a facet is always optional — the invite row glows softly when you have one.

Mid-fight **Esc** opens a soft pause (**Resume · Moves · Rift Hub · Quit**). Esc / Back from pause resumes. **Moves** toggles a weapon movelist overlay for your current arm. Pause → Rift Hub also re-inits the menu chronicle.

### Weapon select
- **Arrows / A–D / 1–4** (keyboard) or **D-pad / stick** (gamepad) — move cursor
- **Enter / Space / J** or **A** — confirm (advances to **pit select**)
- **Esc** — return to Rift Hub
- **C** / Start — open controls remapping
- **T** or **LB** — toggle **asymmetric** kits
  - Mirror (default): one pick, both fighters get that weapon
  - Asymmetric: confirm **your** arm first, then the **rival** kit; second confirm goes to pit select
  - **Tab** / gamepad **B** — step back from rival pick to your arm
- **Delete / Backspace** — Shatter Rival (wipe learned weights; Legend untouched)

### Pit select (after arms)
- **↑↓** / stick — **Classic Obsidian** · **The Cage** · **Hollow Crown** · **Spire Walk** · **Twin Moats** · **Shard Garden** · **Eclipse Well** · **Rift’s Choice** (random among the seven)
- **Enter / A** — enter the pit and start the duel
- **Back / B** — return to weapon select
- **Esc** — return to Rift Hub

| Pit | Feel |
|-----|------|
| Classic Obsidian | Open disk; rim-out lethal |
| The Cage | Outer walls; KO-primary |
| Hollow Crown | Center well + outer rim |
| Spire Walk | Bridges over void |
| Twin Moats | Wide ring with two offset wells |
| Shard Garden | Fractured pads / bridge panes over void; a slick pane west |
| Eclipse Well | Sealed iron ring around a hungry center well |
| Rift’s Choice | Mirror picks any of the seven |

The Hub faintly ghosts your **last pit** behind the idle twins.

### Mouse & keyboard (fight) — twin-stick
- **WASD** / arrows — move
- **Mouse** — aim / facing (look at where you want to strike)
- **Shift** — dash
- **LMB** / **J** — light attack
- **RMB** / **K** — heavy attack (hold to charge with bow)
- **Mouse4** / **L** — block (hold)
- **MMB** / **Space** — finisher (meter full)
- **R** — rematch / reset round (or reset binds on the controls screen)
- **M** — mute audio
- **I** — Practice only: toggle infinite HP
- **O** / pad **View** — Practice only: cycle Teach/Break drill (Off → Teach Block → Teach Dash → Break Rush)
- **F12** — photo freeze during a duel: world holds still; arrows orbit, +/- zoom, F12 saves `screenshot_last.png`, Esc resumes
- **Feint** — tap Light while a heavy is charging past half: cancel into a step-fake (1.2s cooldown)
- **Parry** — Light in the first blink of an enemy swing staggers them and feeds your finisher meter
- **Esc** — soft pause (Resume · Moves · Rift Hub · Quit)

Facing follows the mouse while you strafe with WASD. Soft aim-assist only kicks in if mouse aim is unavailable.

### Settings additions

**Screen** section scales film grain, edge fringing and corner shade. **Rift** section picks the arena season (**Auto · Ash · Flood · Eclipse** — palette-only) and toggles the **Living Floor**: on Classic, the first KO of a match tears a new hole open mid-bout.

### Daily Mirror

One seeded modifier per day (Low-Grav Dash, Twin Meter, Hush Round, Living Floor, Mirror Spawn). The Hub tags today’s rift under the chronicle with your streak; Chronicle keeps it quiet-side. Wins keep the streak alive across days.

### Wager the Edge

On weapon select, **W** arms a cosmetic stake for the next bout. Win and the Hub remembers a hotter ember (Chronicle shows your tier: Unblooded → Ember-Touched → Hot-Handed).

### Style Exchange

Chronicle screen: **E** copies your rival to the clipboard as a share code; **I** opens someone else’s code and installs their mirror. Nothing leaves your machine but the code you choose to paste.

### Mind Games

Feints and parries are real verbs — and the mirror learns them like any other habit. Fake a heavy and the copy starts faking too.


### Gamepad (Xbox layout) — twin-stick
- **Left stick** — move
- **Right stick** — aim / facing
- **RB** — dash
- **A** — light
- **B** — heavy (hold to charge bow)
- **X** — block
- **Y** — finisher
- **Start** — open controls remapping (menus)

HUD switches hints based on the last device you used. When asymmetric, the fight HUD shows both weapon names (ember left, mercury right).

### Match Over

Results card shows winner (or **PRACTICE COMPLETE**), Legend · Awakening titles, ember vs mercury weapon names, and round pips. Cursor defaults to **Rematch**.

- **↑↓** / stick — move cursor (Rematch · Swap arms · Past Self · Change arm · Rift Hub)
- **R** / Enter / **A** — confirm selection (**R** always rematches)
- **S** — swap arms rematch
- **F** / pad **X** — Past Self (greyed / no-op until a snapshot exists; hidden meaning in Practice)
- **W** / Tab / **Y** — change arm (weapon select)
- **H** / Esc / Back — Rift Hub

Practice bouts keep Hub / Rematch; they do not advance the chronicle or meaningfully offer Past Self. Optional **Teach/Break** drills (**O** / View) bias the scripted mirror only inside Practice — live Duel and Trials are untouched.

## Layout

| Path | Role |
|------|------|
| `src/main.c` | Window, fixed 60 Hz loop |
| `src/core/` | Game shell, shared types, silent profile |
| `src/fight/` | Arena combat + input/aim |
| `src/weapons/` | Four weapon kits |
| `src/nn/` | Hand-rolled MLP |
| `src/rival/` | Observation, imitation rival |
| `src/render/` | Obsidian Rift visuals (hub, pause, select) |
| `saves/` | Profile, rival weights, snapshot, controls, facets |
| `third_party/raylib/` | Vendored via `make setup` |

## Dual progression (M7)

Two diegetic axes — never shown as XP bars:

- **Ember Legend** (you): SPARK → KINDLED → BLAZE → INFERNO — earned by playing / winning; stored in `saves/profile.md`
- **Mercury Awakening** (mirror): MERCURY → HOLLOW → ECHO → APEX — driven by learning

The Hub chronicle is one flavor line, e.g. *“SPARK faces ECHO · 7 duels in the rift”*. Shatter resets Awakening + Past Self; Legend persists.

## Learning rival (M4)

The mercury twin records your play and imitates between rounds (real C neural net, no PyTorch).
Awakening shows as plating / label (MERCURY → HOLLOW → ECHO → APEX), not a sync meter.
**Shatter Rival** (Hub confirm, or Delete / Backspace on weapon select) wipes what it learned — including any frozen past-self snapshot. Your Ember Legend is untouched.

## Rematch Past Self (M6)

After a match ends, a snapshot of the rival’s weights is kept so you can fight that exact version again:

- From **Match Over:** **F** / gamepad **X** (greyed until a snapshot exists; not offered in Practice)
- From **Rift Hub:** **Past Self** (greyed until a snapshot exists)
- **R** / Enter / **A** — normal rematch against the live learning rival (also refreshes the past-self snapshot)
- **W** / Tab / **Y** — return to weapon select (clears frozen mode)

In a frozen rematch the HUD shows a **PAST SELF / FROZEN MIRROR** badge. Shatter Rival clears the snapshot along with live weights. Frozen bouts do not advance your Legend.

## Facets (P10) & Facet Fusion (P12)

Strong habits can crystallize into a **Facet** — a frozen rival policy with a personality title (The Rush, The Camp, …), stored under `saves/facets/`. Cap is **5**; same-archetype recapture upgrades that slot.

- **Hub:** Portrait Wall masks + **Face …** invite (ember glow; never auto-starts)
- **Duel:** Frozen policy, labeled; no learning while facing a facet
- **Shatter:** Live mercury mirror wipes; facets/scars stay on the wall
- **Invite pick:** Crystallize points `invite_slot` at the newest facet; on the Face Facet row, **Left/Right** cycles among owned facets
- **Facet Fusion:** Hub row (greyed until **2+** facets) queues owned facets and fights them in order; no learning during legs; Match Over offers the next facet or returns home when the gauntlet seals

## Rift Trials (P11)

Hub → **Trials** opens a short list of structured challenges (ring-out only, cage KO race, Hollow Crown well, Spire dare, asymmetric Mirror Hands). Clearing writes local progress under `saves/trials.md`. Trials do not train the live rival and do not use Practice drills.

## Weapon Mastery (P11)

Wins with each arm earn diegetic mastery titles (shown in armory / HUD). Beating APEX with a weapon can leave a mercury nick — cosmetic career flavor, never pay-to-power.

## Practice Teach/Break (P11)

In a Practice bout, cycle drills with **O** / pad **View**:

| Drill | Mirror bias |
|-------|-------------|
| Off | Normal scripted + learned blend |
| Teach Block | Locks to block in range |
| Teach Dash | Dash-heavy locomotion |
HUD shows **PRACTICE** or **PRACTICE · \<drill\>**. Pause → Moves still works. Drills never affect Duel, Past Self, Facets, or Trials.

## Nemesis & tallies (P14)

The Chronicle tracks which facet archetype takes the most toll (**Nemesis**, once you’ve traded 3+ bouts with one) and wins per pit. The rival-exchange rows sit under it.
