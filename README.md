<div align="center">

# ⚡ Mirror Duel: Redline Sector

### *Walk the shaft. Strip the frame. Fight what the Corps kept.*

**v1.4.0** · Twin-stick mech combat · Roguelike Descent · Echo rivals that learn you

<br>

| | |
|:---:|:---:|
| 🔥 **Hot trace** — your habits, your loadout, your mistakes | 🧊 **Cold copy** — contacts that rhyme your tells until the finale |

<br>

> *"Clearance: SGT. Last sortie on file. Pattern density rising."*  
> — Bay 7 after-action terminal

</div>

---

## What is this?

**Mirror Duel: Redline Sector** is a stylish **1v1 mech fighter** dressed as a military proving ground — rain on the hangar roof, diesel in the air, fluorescent wash on cold steel. Under the decommissioned dome, the **Imprint Corps** still runs behavioral trials. Every sortie you walk down **records** how you move, when you swap arms, and what you do when cornered.

The headline mode is **Descent**: brief at **Bay 7**, descend a **9-node shaft**, draft parts between floors, and survive until **The Prime Draft** — the contact that kept *everything* you taught it.

No engine. No PyTorch. Just C, raylib, and a hand-rolled neural net pretending to be classified science.

---

## Why it's weird (in a good way)

<table>
<tr>
<td width="50%" valign="top">

### 🤖 Build the frame
**Garage assembly** with 10 part slots — head, core, four leg architectures, twin hardpoints, support systems. Nine weapon kits from blades to missile racks. **Hard-swap** mid-fight: strip an arm while the frame still moves. The recorder logs *when* you do it.

</td>
<td width="50%" valign="top">

### 👤 Fight yourself
**Sortie Contacts** start as strangers. By the shaft's end they're **Echo Copies** — incomplete drafts that learned your dash timing, your block habit, your panic swap. Finale: **The Prime Draft**. Same kit. Same tells. Worse fidelity.

</td>
</tr>
<tr>
<td valign="top">

### 🎲 Roguelike Descent
Node map with combat, **Field Strip** drafts, **Blacksite** gambles, armory stops, and ghost salvage from cleared runs. Crash mid-run? Whisper resume. Give up? Your dogtag stays on the board.

</td>
<td valign="top">

### 🎵 Scene playlists
Original procedural score — muddy hangar hum in Bay 7, tense lobby on the Descent brief, fight beds that escalate as you push deeper. Boot seal → hub → draft → shaft combat → results terminal.

</td>
</tr>
</table>

---

## The loop

```
  BAY 7 ──► DESCENT LOBBY ──► NODE 1 ──► … ──► NODE 9 ──► PRIME DRAFT
    │              │              │
    │              │              ├── Fight (twin-stick arena combat)
    │              │              ├── Field Strip (pick a part)
    │              │              ├── Blacksite (risk/reward mod)
    │              │              └── Ghost salvage (past runs)
    │              │
    └── Garage ◄───┴── Arm between nodes · blueprint unlocks · EN economy
```

**Primary verb:** *Descent.*  
**Secondary scars:** Imprint invites · Purge Echo Line · deferred Duel / Trials / Facet gauntlets (still in the build, tucked off the main nav).

---

## World flavor

| Fiction | What you actually do |
|---------|----------------------|
| **Redline Sector** | Decommissioned colony dome + orbital lift shaft |
| **Sortie Operator** | You — PVT → CPL → SGT → WO → LT |
| **Frames** | Procedural mech silhouettes (biped / reverse / quad / tank legs) |
| **Imprint Scar** | Crystallized habit-mask rival — optional side bout |
| **Purge Echo Line** | Wipe the live learning rival; Legend and scars stay |
| **Dogtags on the wall** | Ghost replays from your cleared runs |

Palette lock: **surplus olive · rust · dirty amber · gray-green fluorescent** — gritty low-tech mech, not arcade cyan neon.

---

## Controls (quick ref)

| Input | Action |
|-------|--------|
| **WASD** / left stick | Move |
| **Mouse** / right stick | Aim & facing |
| **Shift** / RB | Dash |
| **LMB** / A | Light attack |
| **RMB** / B (hold) | Heavy / bow charge |
| **Mouse4** / X | Block |
| **MMB** / Y | Finisher (meter full) |
| **Esc** | Pause · menus |

**C** / Start opens remapping anywhere in menus. Full bind list lives in-game under **Controls**.

---

## Screenshots & status

> 🚧 Visuals are **procedural primitives** (cubes, cylinders, stencil HUD) — no mesh pipeline yet. Combat feel and Descent loop are the focus. Playtest build; art pass ongoing.

| Platform | Status |
|----------|--------|
| Linux (native) | ✅ `make` |
| Linux (AppImage) | ✅ `make package` |
| Windows (cross) | ✅ `make windows` |

---

<br>

<div align="center">

# ─── Implementation ───

*Everything below is for builders, contributors, and the dangerously curious.*

</div>

---

## Tech stack

| Layer | Choice |
|-------|--------|
| Language | **C11** |
| Graphics / input / audio | **raylib 5.5** (vendored) |
| Rival brain | Hand-rolled **MLP** — imitation learning between rounds |
| Build | **Make** (primary) · CMake optional |
| Tick rate | Fixed **60 Hz** (`MD_TICK_HZ`) |
| Binary | `mirror_duel` |

No Unity. No Godot. No PyTorch. Weights save to `saves/` as plain files.

---

## Requirements

**Linux**
- GCC (C11), Make
- OpenGL + X11 dev libs (`libgl`, `libx11`, …)
- Optional: CMake ≥ 3.16

raylib is cloned into `third_party/raylib` on first build via `make setup`.

---

## Build & run

```bash
make setup    # first time: vendor raylib 5.5
make
./mirror_duel
```

**CMake alternative:**
```bash
cmake -S . -B build && cmake --build build
./build/mirror_duel
```

**Tests (headless):**
```bash
make test
```
Runs six suites: `nn`, `obs`, `loadout`, `fight`, `profile`, `mech_render`.

---

## Release packaging

Outputs under `dist/` (gitignored).

| Target | Command | Output |
|--------|---------|--------|
| Linux AppImage | `make package` | `dist/linux/Mirror_Duel-<ver>-x86_64.AppImage` |
| Linux portable ELF | `make portable` | Zig-built glibc 2.35 binary |
| Windows zip | `make windows` | `dist/windows/Mirror_Duel-<ver>-windows-x86_64.zip` |

AppImage saves: `~/.local/share/mirror-duel/saves/`  
Windows: keep `assets/` beside `MirrorDuel.exe`.

---

## Project layout

```
src/
├── main.c              # Window + 60 Hz loop
├── core/               # Game shell, scenes, profile, settings, version
├── parts/              # Part catalog (10 slots, leg types, weapons)
├── loadout/            # MdMechLoadout, derived stats, migration
├── fight/              # Movement, combat, EN economy, input, aim
├── weapons/            # Attack defs, hardpoint kits
├── arena/              # Pit geometry + collision
├── riftrun/            # Descent nodes, drafts, ghosts, run save
├── rival/ + nn/        # Observation vector + MLP imitation rival
├── render/             # 3D draw, HUD, Bay 7, Garage, VFX
├── audio/              # Scene music playlists + procedural SFX
├── facet/ + trial/     # Deferred side modes (facets, trials)
assets/
├── music/              # Scene .ogg tracks (+ .mid sources)
└── icon.png            # Window / AppImage icon
docs/                   # Systems, lore, phases, design north star
saves/                  # Profile, weights, controls, riftrun runs (runtime)
```

---

## Architecture

```
src/main.c
  └─ MdGame (types.h)
       ├─ scene router          core/game.c
       ├─ parts / loadout       parts/, loadout/
       ├─ fight sim             fight/, weapons/, arena/
       ├─ rival / imprint       rival/, nn/
       ├─ Descent (Rift Run)    riftrun/
       ├─ meta                  profile, mastery, facet, trial
       ├─ render / UI           render/
       └─ audio                 audio/
```

### Scenes (`MdScene`)

| Scene | Role |
|-------|------|
| `BOOT` | Brand splash |
| `MENU` | Bay 7 hub (Descent-first) |
| `GARAGE` | Modular frame assembly |
| `RIFT_RUN` | Descent lobby / continue / ghosts |
| `RIFT_DRAFT` | Field Strip / Blacksite picks |
| `FIGHT` | Live bout |
| `MATCH_OVER` | Results + next actions |
| `WEAPON_SELECT` | Legacy armory (trials / gym paths) |
| `SETTINGS` / `CONTROLS` / `PAUSE` / `CREDITS` | Shell |

Bay 7 primary nav: **Descent → Imprint Scar → Purge Echo Line → Settings → Controls → Credits → Quit**

---

## Learning rival (implementation)

- **Observation:** 42-float vector (`MD_NN_INPUT`) — position, velocity, weapon state, opponent cues
- **Policy:** Small MLP trained via imitation on player inputs between rounds
- **Awakening tiers:** MERCURY → HOLLOW → ECHO → APEX (mercury plating / label, not an XP bar)
- **Past Self:** Frozen weight snapshot — rematch exact prior version
- **Facets:** Crystallized habit policies (`saves/facets/`, cap 5)
- **Shatter / Purge:** Wipes live weights + snapshot; Ember Legend + facet scars persist

Player-facing copy never says "neural net" — use **imprint**, **echo**, **draft**, **fidelity**.

---

## Mech loadout (1.4.0)

| System | Detail |
|--------|--------|
| Slots | Head, core, legs, L/R arms, L/R weapons, booster, radiator, radar, reform |
| Leg types | Biped · Reverse-joint · Quad · Tank (distinct movement + EN curves) |
| Weapons | 9 kits — melee, pole, bow, cannon, missile, shield, etc. |
| EN economy | Dash/boost spend + recharge delay; part-derived caps |
| Progression | Blueprint unlocks (persistent) + run salvage (Field Strip) |
| Renderer | `mech_assembly.c` + `mech_render.c` — procedural silhouettes per slot |

---

## Arenas

| Pit | Feel |
|-----|------|
| Classic Obsidian | Open disk; rim-out lethal |
| The Cage | Outer walls; KO-primary |
| Hollow Crown | Center well + outer rim |
| Spire Walk | Bridges over void |
| Twin Moats | Wide ring with two offset wells |
| Shard Garden | Fractured pads over void |

Descent pulls arena context per node; Hub duels use pit select.

---

## Docs

| Doc | Purpose |
|-----|---------|
| [docs/SYSTEMS.md](docs/SYSTEMS.md) | Full systems inventory |
| [docs/RIFT_FRAMES.md](docs/RIFT_FRAMES.md) | Product north star |
| [docs/LORE_WORLD.md](docs/LORE_WORLD.md) | Redline Sector canon |
| [docs/RF_PHASES.md](docs/RF_PHASES.md) | RF0–RF8 phase checklist |
| [docs/ISSUES_AND_VISION_GAPS.md](docs/ISSUES_AND_VISION_GAPS.md) | Known visual / feel gaps |

---

## License

Source not yet under an SPDX license file — treat as **all rights reserved** unless otherwise noted. Open an issue before redistribution.

---

<div align="center">

**Built with stubbornness, raylib, and too many cubes.**

*Mirror Duel: Redline Sector* · `1.4.0`

</div>
