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

### Keyboard
- **WASD** / arrows — move
- **Shift** — dash
- **J** — light attack
- **K** — heavy attack (hold to charge with bow)
- **L** — block (hold)
- **Space** — finisher (meter full)
- **R** — rematch / reset round
- **Esc** — quit

Keyboard has light **aim assist**: soft tracking toward the rival when idle, snap-on-attack within a forgiving cone, slightly wider melee hitboxes up close, and gentle bolt homing for the bow.

### Gamepad (Xbox layout)
- **Left stick** — move
- **Right stick** — aim / facing
- **RB** — dash
- **A** — light
- **B** — heavy (hold to charge bow)
- **X** — block
- **Y** — finisher
- **D-pad / LB/RB** — weapon select navigation
- **A** — confirm weapon

HUD switches hints based on the last device you used.

## Layout

| Path | Role |
|------|------|
| `src/main.c` | Window, fixed 60 Hz loop |
| `src/core/` | Game shell + shared types |
| `src/fight/` | Arena combat + input/aim |
| `src/weapons/` | Four weapon kits |
| `src/nn/` | Hand-rolled MLP |
| `src/rival/` | Observation, imitation rival |
| `src/render/` | Obsidian Rift visuals |
| `saves/` | Persistent rival weights |
| `third_party/raylib/` | Vendored via `make setup` |

## Learning rival (M4)

The mercury twin records your play and imitates between rounds (real C neural net, no PyTorch).
Awakening shows as plating / label (MERCURY → HOLLOW → ECHO → APEX), not a sync meter.
**Shatter Rival** on the weapon select screen (Delete / Backspace) wipes what it learned.
