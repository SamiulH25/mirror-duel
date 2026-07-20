# Mirror Duel

Stylish 1v1 arena fighter (Obsidian Rift): ember you vs a mercury rival that learns your habits. C11 + raylib, hand-rolled MLP later — no game engine, no PyTorch.

See [PLAN.md](PLAN.md) for the design bible.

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

## Controls

Defaults below. From the **Rift Hub**, weapon select, or Match Over, press **C** / Start to open remapping — rebind Dash, Light, Heavy, Block, and Finisher (WASD / sticks stay fixed). **R** resets defaults; Esc / Back returns (prefers the Hub when the prior scene was boot/pause). Binds persist in `saves/controls.cfg`.

### Rift Hub loop (M7)

Cold boot shows a short brand splash, then the **Rift Hub** (`MD_SCENE_MENU`):

| Entry | Action |
|-------|--------|
| **Duel** | Weapon select → fight |
| **Rematch Past Self** | Jump into a frozen snapshot bout (greyed until you’ve finished at least one live match) |
| **Controls** | Remap binds; Esc returns to Hub |
| **Shatter Rival** | Two-step confirm — wipes mercury weights + Past Self; **Ember Legend stays** |
| **Quit** | Leave the game |

**Esc** on the Hub quits. After a duel, Match Over can send you home with **H** / Esc / Back (calls `md_menu_init`, refreshing Legend + Awakening).

Mid-fight **Esc** opens a soft pause (Resume · Rift Hub · Quit). Esc / Back from pause resumes. Pause → Rift Hub also re-inits the menu chronicle.

### Weapon select
- **Arrows / A–D / 1–4** (keyboard) or **D-pad / stick** (gamepad) — move cursor
- **Enter / Space / J** or **A** — confirm
- **Esc** — return to Rift Hub
- **C** / Start — open controls remapping
- **T** or **LB** — toggle **asymmetric** kits
  - Mirror (default): one pick, both fighters get that weapon
  - Asymmetric: confirm **your** arm first, then the **rival** kit; second confirm starts the match
  - **Tab** / gamepad **B** — step back from rival pick to your arm
- **Delete / Backspace** — Shatter Rival (wipe learned weights; Legend untouched)

### Keyboard (fight)
- **WASD** / arrows — move
- **Shift** — dash
- **J** — light attack
- **K** — heavy attack (hold to charge with bow)
- **L** — block (hold)
- **Space** — finisher (meter full)
- **R** — rematch / reset round (or reset binds on the controls screen)
- **M** — mute audio
- **any attack** during stare-down / reform — skip cinematic
- **Esc** — soft pause (Resume · Rift Hub · Quit)

Keyboard has light **aim assist**: soft tracking toward the rival when idle, snap-on-attack within a forgiving cone, slightly wider melee hitboxes up close, and gentle bolt homing for the bow.

### Gamepad (Xbox layout)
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
- **R** / Enter / **A** — rematch the live learning rival
- **F** / pad **X** — Rematch Past Self (frozen snapshot)
- **W** / Tab / **Y** — change arm (weapon select)
- **H** / Esc / Back — Rift Hub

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
| `saves/` | Profile, rival weights, snapshot, controls |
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

- From **Match Over:** **F** / gamepad **X**
- From **Rift Hub:** **Rematch Past Self** (greyed until a snapshot exists)
- **R** / Enter / **A** — normal rematch against the live learning rival (also refreshes the past-self snapshot)
- **W** / Tab / **Y** — return to weapon select (clears frozen mode)

In a frozen rematch the HUD shows a **PAST SELF / FROZEN MIRROR** badge. Shatter Rival clears the snapshot along with live weights. Frozen bouts do not advance your Legend.
