# Mirror Duel — Post-M7 Development Plan

> Phased roadmap from the ideas board ([IDEAS.md](IDEAS.md)).  
> Platform complete through **M7** (Hub, Legend/Awakening, Past Self, arenas = Classic only).  
> Last updated: 2026-07-22.

**Priority order (unchanged):** Fun / juice → Spectacle → Weapon & arena expression → Rival learning → Code elegance.

**North star for this roadmap:** The game feels *content-rich* and *finished* — a living rift you return to — without becoming an RPG or online service.

**Post-alpha exploration (not scheduled into P8–P13 yet):** [docs/RIFT_FRAMES.md](docs/RIFT_FRAMES.md) — mech loadout roguelike, clone pilots, equal-weight finale. Capture decisions there as we go; promote into a P14+ phase when we commit to build.

---

## Locked product decisions (for planning)

| Topic | Decision |
|-------|----------|
| Facets | **Stack / collect** up to **5** visible; older weak ones can be overwritten by stronger same-archetype |
| Shatter | Wipes **live** mirror + snapshot; **Facets remain as scars** (ghost plates / darker Hub) |
| Remembers fights | **Invite only** (never force a duel from Hub idle) |
| Arenas MVP | **Classic, Cage, Hollow Crown, Spire Walk** (P9) + **Twin Moats, Shard Garden** (P12) — player pick + optional Rift’s Choice |
| Holes | Same **ring-out cinema** family; optional camera bias toward well (not a second system) |
| Learning vs arenas | **Phase 2:** arena-agnostic learning; **Phase 5+:** optional hole/wall obs if needed |
| Scope ban | No multiplayer, ranked, shops, sync UI, full cinematic campaign |

---

## Phase map (overview)

```
P8  Foundation Polish     guaranteed hits that make every session better
P9  Arena Engine          layouts with teeth (6 pits by P12)
P10 Facets × Remembers    identity content (ghosts + living Hub)
P11 Trials & Mastery      structured goals + weapon careers
P12 Depth & Spectacle     advanced arenas, fusion, ceremony, seasons
P13 Release Pass          store-ready settings, credits, balance freeze
```

| Phase | Codename | Theme | Depends on | Parallel agents? |
|-------|----------|-------|------------|------------------|
| **P8** | Foundation Polish | Safe hits | M7 | Yes (3) |
| **P9** | Obsidian Wounds | Arenas | P8 settings sheet helpful | Yes (3) |
| **P10** | Mirror Memory | Facets + Remembers | P8 results/Hub; P9 optional home-arena | Yes (3) |
| **P11** | Rift Trials | Modes + mastery | P9 layouts; P10 facets nice-to-have | Yes (2–3) |
| **P12** | Deep Rift | Expansion | P9–P11 | Selective |
| **P13** | Seal the Rift | Release | All desired above | Mostly solo / QA |

Estimated effort is **relative** (S/M/L), not calendar weeks — tune when we start building.

---

## P8 — Foundation Polish

**Goal:** Every boot → duel → rematch loop feels like a *product*, not a prototype.

**Why first:** Highest ROI, unblocks later UX (pre-Duel sheet, pause movelist, practice for arena tests).

### Deliverables

| ID | Feature | Size | Notes |
|----|---------|------|-------|
| P8.1 | **Results card** (G7) | M | Match Over: winner, pips, weapons, Legend/Awakening titles, then actions |
| P8.2 | **Rematch stickiness** (G4) + **Swap arms** (G11) | S | Default cursor Rematch; one-button arm flip rematch |
| P8.3 | **Match settings** (G2) | M | Best of 3/5/7, optional time limit, HP Normal/Tank — Hub or pre-Duel |
| P8.4 | **Settings panel** (G9, G5, G14) | M | Volumes (bed/hits/UI), shake/flash, fullscreen/vsync; Controls stays linked |
| P8.5 | **Pause → Moves** (G3) | S | Per-weapon blurbs from existing defs |
| P8.6 | **Practice mode** (G1) | L | Hub entry; dummy/scripted; reset; infinite HP; Classic only |
| P8.7 | **Tutorial** (G8) | M | Skippable; profile flag; teaches rim |
| P8.8 | **Rumble** (G10) | S | Hit / KO / ring-out |
| P8.9 | **Quiet stats** (G12) | S | Hub inspect overlay |
| P8.10 | **Credits / splash replay** (G13) | S | Optional if time; else slip to P13 |

**Defer from G-list:** Photo mode (G6) → P12/P13 (nice, not blocking).

### Technical plan
- Extend `MdProfile` / settings file `saves/settings.cfg` (volumes, display, match defaults).
- `MD_SCENE_SETTINGS` or expand Controls into a tabbed Settings (Display / Audio / Accessibility / Controls).
- Practice = fight flags: `practice_mode`, no rival train/record, no legend gain (or optional).
- Tutorial = scripted present phases or soft gated prompts (don’t hard-lock inputs longer than needed).

### Parallel split
| Agent | Owns |
|-------|------|
| Results & rematch UX | Match Over card, swap arms, rematch focus |
| Settings & a11y | Volumes, display, shake; wire mute into sliders |
| Practice + tutorial | Hub entries, dummy AI, tutorial flow, Moves in pause |

### Exit criteria
- [x] New player can tutorial-skip and still find Moves + Controls
- [x] Rematch is the path of least resistance
- [x] Practice exists for weapon/arena experimentation
- [x] `make && make test` green; no ML jargon on results/stats

**Status:** Shipped (uncommitted with P9 start). Credits optional → P13.

### Fun checklist add
- Would I rematch without thinking?
- Does Match Over feel like an event?

---

## P9 — Obsidian Wounds (Arenas)

**Goal:** Four readable pits that change how weapons and ring-out feel (expanded to six in P12).

**MVP roster (P9)**
1. **Classic Obsidian** — open disk (current)
2. **The Cage** — outer walls; KO-primary
3. **Hollow Crown** — center well + outer rim
4. **Spire Walk** — bridges over void

**P12 additions:** Twin Moats · Shard Garden (see P12).

### Deliverables

| ID | Feature | Size | Notes | Status |
|----|---------|------|-------|--------|
| P9.1 | `ArenaDef` data model | M | Walkable regions, holes, wall segments, spawn points | Done |
| P9.2 | Collision / fall rewrite | L | Rim + hole volumes; wall blockers; shared fall cinema | Done |
| P9.3 | Classic port | S | Current behavior as data | Done |
| P9.4 | Cage | M | Walls; ring-out off; KO-primary iron pit | Done |
| P9.5 | Hollow Crown | M | Center well; same KO/fall VFX family | Done |
| P9.6 | Spire Walk | L | Bridges; lethal void between | Done |
| P9.7 | Arena select UI | M | Post-armory; Rift’s Choice random; Arms → Pit → Fight | Done |
| P9.8 | Hub backdrop hint | S | Last arena faintly behind twins | Done |
| P9.9 | Art pass | M | Distinct silhouette + materials per pit | Done (MVP silhouettes) |

**Defer:** Flooded Shelf, Eclipse Well, living floor, wall-run, hazard mix-ins → P12 backlog (Twin Moats / Shard Garden promoted).

### Technical plan
- `src/arena/arena_def.h` + `arena_collision.c`: query `walkable(xz)`, `in_hazard(xz)`, wall normals.
- Fight init loads `MdArenaId`; fighters spawn from def.
- Render: mesh or CSG-ish raylib cylinders/boxes from def; keep Obsidian palette.
- Do **not** expand MLP obs yet; scripted rival already uses distances — verify Edge-safe on bridges.

### Parallel split
| Agent | Owns |
|-------|------|
| Collision engine | Def format, walk/fall/walls, Classic+Cage |
| Crown + Spire | Hole + bridge geometry + spawn safety |
| Select + Hub art | UI pick, Rift’s Choice, backdrop, silhouettes |

### Exit criteria
- [x] Arena select + Rift’s Choice after armory; Hub ghosts `last_arena_id`; pit name on stare / HUD
- [x] All four pits playable in ranked-feeling duels (best-of from P8)
- [x] Mute-test: each pit reads uniquely (disk / iron cage / well / bridges)
- [x] No soft-lock spawns; rival void-nudge on Crown/Spire
- [ ] Bow / Blades / Glaive / Shield each have a “home” pit that feels better — balance feel, iterate in play

**Status:** MVP shipped (uncommitted with P8). Weapon–pit “home” feel is optional playtest polish.

### Fun checklist add
- Does the floor change my decisions?
- Would I pick Cage for a slugfest night?

---

## P10 — Mirror Memory (Facets × Remembers)

**Goal:** The identity feature — collectible past selves + a Hub that shows the rift noticed.

**Build the vertical slice first, then expand.**

### Deliverables

| ID | Feature | Size | Notes |
|----|---------|------|-------|
| P10.1 | Habit detectors | M | Rush / Camp / Wall / Edge / Long Arm signals from demo buffer or match stats |
| P10.2 | Facet store | M | `saves/facets/` — snapshot + archetype id + title + optional home arena |
| P10.3 | Crystallize UX | S | Silent + Remembers glyph/whisper (no modal essay) |
| P10.4 | Hub Facet invite | M | Secondary CTA “Face the Rush”; grey until owned; ember glow; L/R cycle |
| P10.5 | Facet duel | M | Frozen policy + label + plating tint; no learning |
| P10.6 | Remembers beats | M | First crack, twin regard, scarred rift after Shatter |
| P10.7 | Portrait Wall (N) | M | Masks for owned facets; defeated cracked/dim; Shatter scars, doesn’t erase |
| P10.8 | Cap & overwrite rules | S | Max 5; same-archetype upgrade path |
| P10.9 | Apex Scar + Hollow Echo | S | Special facets from milestones |

**Defer:** Facet Fusion, Unfinished, Letter from Tomorrow, Pilgrimage, Silence Round → P12.

### Technical plan
- Extend rival snapshot API: named slots, not one global Past Self (keep Past Self as “latest live freeze”).
- Detectors: match-end heuristics (dash-ins, block time, edge time, weapon id) — ship simple, tune later.
- Hub state machine for Remembers one-shots (profile flags already exist for whispers).

### Parallel split
| Agent | Owns | Status |
|-------|------|--------|
| Facet pipeline | Detect, save/load, duel wiring | **Done** — Rush/Edge tuned; Hollow Echo; frozen duel |
| Remembers presentation | Glyphs, whispers, Hub poses, Shatter scars | **Done** — scar veil, glyphs, twin regard, crystallize flash |
| Portrait Wall + Hub CTA | Collection art, invite UX, cap rules | **Done** — masks + ember invite + L/R cycle |

### Exit criteria
- [x] After ~5–10 matches, at least one facet can appear for a normal player
- [x] Facing a facet is obviously different from live mirror (label + no learning)
- [x] Hub mute-test shows *memory* (glyph / masks / invite) without text walls
- [x] Shatter: live mirror gone; scars/facets remain

**Status:** MVP shipped (uncommitted with P8–P9). Invite-only facet fights; no forced Remembers duels.

### Fun checklist add
- Did I say “rude” to a past me?
- Does the Hub feel changed after a facet is born?

---

## P11 — Rift Trials & Weapon Mastery

**Goal:** Structured goals so players have somewhere to *point* their skill.

### Deliverables

| ID | Feature | Size | Notes |
|----|---------|------|-------|
| P11.1 | Trials hub list (A) | M | 5 best-of-1 challenges |
| P11.2 | Trial rules engine | M | Win predicates: ring-out only, finisher KO, asymmetric preset, timer survive, arena lock |
| P11.3 | Rewards | S | Unlock arena skin or facet invite flavor; never pay-to-power |
| P11.4 | Weapon Mastery (B) | L | Per-weapon titles; wins-with-weapon; one finisher variant *or* idle VFX per arm |
| P11.5 | Teach/Break (H) | M | Optional drills in Practice — lock mirror verb |
| P11.6 | Armory nicks (L) | S | Mercury nick on weapons that beat APEX |

**Example Trials (draft)**
1. **Rim Law** — Classic; only ring-outs count  
2. **Cage Heat** — Cage; first to 2 KOs; no time stalls  
3. **Crown Control** — Hollow Crown; touch the well = loss  
4. **Spire Dare** — Spire; win without falling  
5. **Mirror Hands** — Asymmetric preset (player Bow / rival Blades)

### Parallel split
| Agent | Owns | Status |
|-------|------|--------|
| Trial rules + UI | Predicates, list, rewards hooks | **Done** — filter-before-award; sealed UI; all-5 whisper |
| Mastery | Profile fields, titles, finisher/VFX unlock | **Done** — armory/HUD titles + apex nicks + tier-3 hint |
| Drills | Teach/Break in Practice | **Done** — O cycles Block/Dash/Break Rush |

### Exit criteria
- [x] Clearing all 5 Trials feels like a mini-campaign (progress save + sealed reward whisper)
- [x] Each weapon has a visible mastery title in armory/HUD
- [x] Trials reuse P9 pits (no one-off geometry)

**Status:** MVP shipped on top of `4ae55ee` (polish uncommitted). No pay-to-power rewards.

### Fun checklist add
- Would I chase the next Trial seal tonight?
- Does my arm’s title make me want to stick with it?

---

## P12 — Deep Rift

**Goal:** Spectacle and depth after the spine is solid. Pick 3–5; do not boil the ocean.

**Sprint pick (this pass):** Twin Moats + Shard Garden + Facet Fusion.

### Shipped this pass

| Item | Notes | Status |
|------|-------|--------|
| Twin Moats | Two offset wells; `MD_ARENA_TWIN_MOATS` | **Done** |
| Shard Garden | Fractured bridge panes; `MD_ARENA_SHARD_GARDEN` | **Done** |
| Facet Fusion | Gauntlet through owned facets (needs 2+); `md_game_begin_fusion` + Match Over advance | **Done** — Hub row greyed until 2+ facets |

### Candidate backlog (remaining)

| Priority | Item | Why |
|----------|------|-----|
| 1 | Arena material seasons (Ash / Flood / Eclipse skins) | Cheap variety |
| 2 | Eclipse Well + Living Floor (P) | Dread peak |
| 3 | Ember Pilgrimage (O) | Ceremony |
| 4 | Photo mode (G6) + Spectator Ghost (D) | Shareability |
| 5 | Wall-run (R), hazard mix-ins, Mirror-Only Hazards (Q) | Spice |
| 6 | Daily modifier (C), Wager (G) | Optional meta |
| 7 | Dual Voice (E), Letter (K), Unfinished (J), Silence (M) | Lore garnish |

### Exit criteria (phase-level)
- [x] At least two new arenas *or* one Fusion + one ceremony shipped *(Twin Moats + Shard Garden)*
- [x] Facet Fusion discoverable from Hub (labels + confirm path; needs 2+ facets)
- [ ] Nothing regresses P8–P11 fun checklist

**Status:** Arenas + Fusion Hub path shipped this pass.

---

## P13 — Seal the Rift (release pass)

**Goal:** Something you could hand a friend without apologizing. Codename **Seal the Rift** (`MD_VERSION_STRING` `"1.0.0"`).

### Deliverables
- Balance pass across weapons × pits (4 MVP + 2 P12)
- Rival learning sanity on new pits (hole-suicide rate)
- Full Settings completeness (anything slipped from P8) — **panel present** (volumes, shake/flash, display, rumble, best-of, HP, round timer)
- Credits scene + version string + known-issues silence
- README / control card final
- Optional: trailer checklist mute-test per arena + Hub Remembers
- Performance pass (particle / VFX soft-caps on busy pits)
- Package Windows/Linux executables — **deferred** (not this pass)

### Progress
| Item | Status |
|------|--------|
| `version.h` (`1.0.0` / Seal the Rift) | Done |
| Credits scene (`credits.c`; Esc/Confirm → Hub) | Done — Hub **Credits** row wired |
| README control card / 6 pits / Fusion / Credits / version | Done this pass |
| VFX soft-cap (prefer trail eviction; skip soft trails near `MD_MAX_VFX`) | Done this pass |
| Settings completeness vs README | OK (no gap) |
| Balance / learning sanity playtest | Open |
| Executable packaging | Deferred |

### Exit criteria
- [x] Version string + Credits scene exist
- [x] README documents Hub loop, six pits + Rift’s Choice, Fusion (2+), Credits
- [x] Particle/VFX pool bounded; busy arenas prefer dropping trails
- [x] Hub rows for Fusion / Credits labeled
- [ ] Cold boot → tutorial/skip → duel → facet invite path discoverable cold
- [ ] 30-minute playtest: “I’d play again tomorrow”
- [ ] No critical soft-locks; saves robust

**Status:** Docs + VFX soft-cap landed; balance playtest remains. Packaging deferred.

---

## Dependency graph

```mermaid
flowchart LR
  M7[M7 Hub Platform] --> P8[P8 Foundation Polish]
  P8 --> P9[P9 Arenas]
  P8 --> P10[P10 Facets Remembers]
  P9 --> P10
  P9 --> P11[P11 Trials Mastery]
  P10 --> P11
  P11 --> P12[P12 Deep Rift]
  P12 --> P13[P13 Release]
  P8 --> P13
```

**Critical path to “content-rich identity”:** P8 → P9 → P10.  
**Critical path to “modes & goals”:** P8 → P9 → P11.  
P10 and P11 can overlap after P9.1–P9.6 land.

---

## Suggested build order inside each phase

Use the same method that shipped M5–M7:
1. Land shared contracts / types  
2. 2–3 parallel agents with file ownership  
3. Integrate, playtest fun checklist, commit milestone  

### Milestone commits (proposed messages)
- `Ship P8 foundation polish (results, settings, practice)`  
- `Ship P9 arena engine (Cage, Crown, Spire)`  
- `Ship P10 facets and Remembers`  
- `Ship P11 trials and weapon mastery`  
- `Ship P12 deep rift slice`  
- `Seal P13 release pass`

---

## Risk register (roadmap-specific)

| Risk | Phase | Mitigation |
|------|-------|------------|
| Arena collision eats months | P9 | Only 4 layouts; data-driven circles/segments first, fancy meshes later |
| Facet detectors feel random | P10 | Start with 2 archetypes (Rush, Edge); show crystallization toast-lite whisper |
| Practice / Trials dilute Hub | P8/P11 | One Hub column: Duel / Practice / Trials / Memory |
| Scope creep from P12 list | P12 | Hard cap: pick 3 items before starting |
| Learning breaks on holes | P9/P10 | Keep train arena-agnostic; strengthen scripted edge/hole push-inward |

---

## What “done” looks like for the roadmap

A friend boots Mirror Duel and can:
1. Learn in tutorial or practice  
2. Duel on **six** different pits with settings they chose  
3. See themselves grow (Legend) beside the mirror (Awakening)  
4. Unlock and fight **Facets** from a Hub that visibly remembers (optional **Facet Fusion** gauntlet)  
5. Chase Trials and weapon mastery for long-term goals  
6. Rematch forever without fighting the menus  
7. Open **Credits** and see version **1.0.0 — Seal the Rift**

---

## Immediate next action

Playtest balance × six pits and cold-boot discoverability. Packaging stays deferred.

Brainstorm continues in [IDEAS.md](IDEAS.md); this file is the **build sequence**.
