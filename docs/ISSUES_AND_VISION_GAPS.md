# Issues & Vision Gaps

> Captures **player/owner feedback** from the Redline Sector pivot through the 1.3.0 black-void crisis, plus an honest gap analysis between the **intended low-tech arena combat look** and **what ships today**.  
> Systems inventory: [SYSTEMS.md](SYSTEMS.md) · Design spine: [RIFT_FRAMES.md](RIFT_FRAMES.md) §0b · Lore: [LORE_WORLD.md](LORE_WORLD.md)

**Last updated:** 2026-07-22  
**Build context:** `1.4.0` / Redline Sector — modular mech overhaul landed in code; art/feel playtest still required.

---

## H. Modular mech overhaul (1.4) — status

| Area | Status | Notes |
|------|--------|-------|
| Parts / loadout / derive | **Done** | 10 slots, 9 weapons, 4 legs; unit tests |
| Garage + blueprints | **Done** | Profile v2 save; starter ownership |
| Field Strip salvage | **Done** | Run-scoped; loss/abort clears |
| Prime / ghost parity | **Done** | Canonical loadout on Prime + ghosts; tests |
| Modular renderer | **Done** | Combat + Garage + draft preview |
| Obs / rival dims | **Done** | Still 42 — archetype bands |
| Visual trailer bar | **Playtest required** | Procedural cubes; not mesh pass |
| Full Descent playthrough | **Playtest required** | Per-leg builds, filing flow |

---

## How to read this doc

| Section | What it is |
|---------|------------|
| **A. Issue register** | Concrete problems you (and playtesters) called out, with status |
| **B. Vision statement** | What “gritty low-tech mech arena combat” means for this project |
| **C. Visual gap matrix** | Vision vs current state, severity, where to fix |
| **D. Feel / design gaps** | Non-visual gaps that still violate the fantasy |
| **E. Priority backlog** | Suggested order if we continue the art/feel pass |

Statuses:

- **Open** — still wrong or unverified in play  
- **Mitigated** — code fix landed; needs fresh local play confirm  
- **Partial** — direction right, execution incomplete  
- **Deferred** — acknowledged, not in scope of last pass  
- **Done** — believed complete (still re-verify after packaging)

---

## A. Issue register (from your feedback)

### A1. Visual overhaul expectation missed (critical, product)

**You said (paraphrased):** RF work was not what you expected. You wanted a **full visual overhaul** away from neon sci-fi toward **gritty low-tech mech combat**. “None of the changes I expected were implemented. I expected better.”

**What actually shipped in RF0–RF8:** Systems, Descent loop, imprint fiction, copy, palette tokens, boxy Frame cubes, Bay 7 shell, mutation/loadout depth. Mostly **systems + language**, not a trailer-ready art rewrite.

**Root mismatch:** Phase checklist treated “world presentation” as skins/copy/silhouette stubs. Your bar was **environment, lighting, material, silhouette, VFX language** — a full aesthetic replacement.

| Status | **Partial / Open** |
|--------|-------------------|
| Evidence | Screenshots still read as dark void + HUD; mech fantasy is primitive cubes |
| Related | §C visual matrix; RIFT_FRAMES §0b |

---

### A2. “Completely broken” — black void scenes (critical, bug)

**You said:** The game is completely / 100% broken. Screenshots: Bay 7 and Descent fights show **near-black 3D**, HUD readable, only a faint dark cube (Frame).

**Diagnosed causes (stacked):**

1. **Arena decks used `DrawCylinder` top caps** that are **backface-culled** from the overhead camera → floor invisible against dark clear.  
2. **Near-black `ClearBackground`** (`~{12,11,9}`) + dark stone colors → no contrast even when something drew.  
3. **Heavy fight vignette** (`md_arena_draw_overlay` bands ~α95) darkened remaining mid-frame.  
4. Hub previously used arena disk + overlay → hangar also vanished (mitigated with hangar cubes + no hub vignette).  
5. Possible **stale AppImage** vs local rebuild confusion when iterating.

**Mitigations landed (need your confirm):**

- Cube-based bright concrete decks + grid + rim (`md_arena_draw_disk`)  
- Cage deck uses same path; spawn pads → cubes  
- Lighter fight/hub clear colors  
- Softened vignette  
- Brighter chassis fill colors  

| Status | **Mitigated — confirm with `./mirror_duel` after `make`** |
|--------|----------------------------------------------------------|
| Risk | Void arenas (Open Fault / bridges) still intentionally dark; Crown wells still use cylinders for shafts |

---

### A3. Slidey movement

**You said:** Make it a little less slidey.

**Change:** `MD_ACCEL` 30→44, `MD_FRICTION` 16→26 (+ rim/overspeed friction already present).

| Status | **Partial** — better, may still feel floaty vs heavy mech weight |
|--------|------------------------------------------------------------------|
| Follow-up | Mech mass by Frame class; dash commit feel; less air-strafe while attacking |

---

### A4. Fighting in a goddamn void

**You said:** Not in a void — unique environments as you progress; randomized challenges.

**Direction shipped:**

- Classic → **Bay Pad** solid `WALLED_DISK`, `rim_lethal = false`  
- Solid arenas default; void only via **Open Fault** / bridge pits  
- Per-node randomized LAW challenges by Act  
- Descent floor skins (surplus → clean-room) as *tint*, not unique geometry packs  

| Status | **Partial** |
|--------|-------------|
| Gap | Skins are decals on the same pad. Still not distinct locations (hangar bay, rain deck, bunker, lift shaft interior, etc.) |

---

### A5. Ring-out should be rare

**You said:** Most levels should **not** have falling-off as a loss factor.

**Shipped:** Bay Pad / Cage non-lethal rim; Lip Law gated off solid floors; Open Fault / bridge pits keep void intentionally.

| Status | **Mostly Done** — verify challenge roller never re-applies Lip Law on solid pads |
|--------|----------------------------------------------------------------------------------|

---

### A6. Most combat should be best of 3

**You said:** Most combat Bo3; exceptions for unique modifiers.

**Shipped:** Descent `rounds_to_win = 2` (first-to-2). Contact Clock / Twin Vein → Bo1.

| Status | **Done** for Descent — gym/default constant still historically first-to-3 |
|--------|--------------------------------------------------------------------------|

---

### A7. Playtester: AI suicide / boring camera (historical)

**Reported earlier:** Rival sometimes suicides into rim; static camera boring.

**Shipped historically:** Rival rim awareness work; **action camera** with interpolation + dash zoom.

| Status | **Partial / recheck** after solid floors (suicide less relevant); camera still simple follow |
|--------|---------------------------------------------------------------------------------------------|

---

### A8. Neon / cyan leftover read

**Observed:** Opponent HUD/bars can still read teal/cyan; VFX and some arena accents historically lava/cyan. Palette ban exists; not every draw site remapped.

| Status | **Partial** |
|--------|-------------|
| Fix area | HUD rival bar, VFX trails, crack cool color aliases, present flashes |

---

### A9. Packaging / glibc / music (historical, mostly resolved)

- Host builds needing GLIBC_2.43 → portable AppImage toolchain  
- Music missing then integrated; unique tracks  
- Prefer AppImage for testers; **local binary for art iteration**

| Status | **Done / process note** |
|--------|-------------------------|

---

### A10. Double-apply Descent fight stamps (bug, fixed in crisis pass)

`md_riftrun_apply_to_fight` could run twice → wiped `next_only`, double-rolled arena/challenge, weird pit locks.

| Status | **Mitigated** — apply once after match reset; verify in long Descent |
|--------|---------------------------------------------------------------------|

---

## B. Vision statement (owner intent)

Synthesized from your lore pivot + visual complaints:

> **Mirror Duel: Redline Sector** should feel like a **low-tech military live-fire range**: muddy Bay 7 hangars, fluorescent tubes, surplus Frames bolted together, hazard tape, diesel and rain — while classified imprint science stays *under* the floorboards. Combat reads as **heavy mech arena fighting**, not neon fighters in a void. Descent is a shaft of **distinct clearance tiers**, not the same glowing disk with different text.

### Visual pillars

1. **Material first** — concrete, rust, olive drab, brass, polymer plating; no arcade neon  
2. **Room, not void** — walls, ceiling cues, props, weather or atmosphere; horizon or enclosure  
3. **Readable Frames** — chunky silhouette, weapon hardpoints obvious, hot-trace vs cold-copy at a glance  
4. **Diegetic HUD** — Corps paperwork / stencil; laminated loadout card; radio static — not esports neon  
5. **Weight** — movement and camera sell mass; impacts feel physical (sparks/dust, not magic glyphs)

### Explicit anti-pillars

- Capsule body + glowing orb head  
- Cyan/magenta energy floors  
- Infinite black abyss as the default “arena”  
- Sci-fi hologram menus as the primary UI language  
- Explaining neural nets in UI

---

## C. Visual gap matrix

Severity: **S0** blocker · **S1** trailer-breaking · **S2** immersion · **S3** polish

| # | Vision | Current state (1.3.0) | Sev | Notes / fix locus |
|---|--------|------------------------|-----|-------------------|
| V1 | Lit, readable combat stage every fight | Was black void; mitigated with cube decks + lighter clear | **S0→verify** | Confirm local build; keep cylinders off overhead lids |
| V2 | Bay 7 is a muddy hangar you *feel* | Hangar cubes + tape + fluoro stub; still sparse / flat lighting | **S1** | `md_render_draw_bay7_hangar`; add ceiling grid, rain streaks, signage, depth fog |
| V3 | Unique environments per Act / node | Same pad geometry + surplus/clean-room decals | **S1** | Need 3–5 real kits (props, walls, sky/shaft backdrop), not only color |
| V4 | Frames look like surplus walkers | Modular assembly — readable silhouettes per leg/weapon; still procedural | **S1** | Playtest leg types + dual-weapon read |
| V5 | Weapons read as bolted hardpoints | Primitive shapes on stubs | **S2** | Per-weapon draw pass; ammo/supp diegetic |
| V6 | Hot amber / cold fluorescent only | Palette tokens exist; some UI/VFX still teal or candy orange | **S2** | Grep remaining bright cyan/orange; rival HUD |
| V7 | Impacts = sparks, dust, shell casings | VFX kinds still spark/slash/clash abstractions | **S2** | `vfx.c` language rewrite |
| V8 | Camera sells mech weight | Action follow + dash zoom; still arcade-top-down | **S2** | Lower FOV, more lag, shoulder bias, landing settle |
| V9 | Lighting = tubes / overcast / shaft light | Flat unlit primitives (raylib default colors) | **S1** | Even fake light: brighter tops, darker undersides, tube quads |
| V10 | Void only when LAW says so | Open Fault / bridges intentional; default solid | **S3** if A5 holds | Keep rare; telegraph visually (“no rail”) |
| V11 | HUD = Corps stencil / paper | Partially there; still mixed arcade layout | **S2** | Typography, panels, remove leftover neon metaphors |
| V12 | Audio matches grit | Music/SFX exist; may still feel “stylish duel” | **S3** | Radio hiss, diesel bay bed, metal footfalls |
| V13 | Trailer still = military range | Docs claim RF7 exit; screenshots contradicted until void fix | **S1** | Re-shoot after V1–V4 |

### Screenshot autopsy (pre-fix fight)

From your broken-state capture:

- HUD: title, FIRST TO 2, BLAZE loadout card, HOLLOW rival bar, Bay Pad, Descent contact line — **UI layer OK**  
- World: black field + one dark cube — **3D deck failed**  
- Rival bar still cyan-leaning — **palette incomplete**  
- “Unloaded” / FRAME MID-SPLIT — systems copy working; art not selling the Frame  

---

## D. Feel & design gaps (non-visual)

| Gap | Vision | Current | Status |
|-----|--------|---------|--------|
| Mech weight | Heavy accel, committed turns | Faster friction but still arena-fighter skate | Partial (A3) |
| Distinct clearance tiers | Different threats + spaces | Challenge roller + skins; same combat stage size | Partial (A4) |
| Clone horror payoff | Late contacts *look* like you | Fidelity + callsign + cold tint; silhouette convergence weak | Partial |
| Dual-arm fantasy | Obvious L/R kit identity | Hard-Swap works; visuals under-sell open-frame | Partial |
| Gym modes | Bay sparring secondary | Deferred from nav (correct product); easy to forget they exist | Deferred OK |
| Art pipeline | Authored meshes / materials | 100% procedural primitives | Structural gap |

---

## E. Priority backlog (suggested)

If continuing the visual/feel pass, recommended order:

1. **Verify void fix** on local `./mirror_duel` (hub + Descent Bay Pad + Cage).  
2. **Kill remaining cyan** in rival HUD + VFX cool accents.  
3. **Bay 7 room pass** — ceiling, lights, props, readable depth (sets the brand).  
4. **Three Descent environment kits** (Act I surplus bay, Act II strip, Act III clean-room shaft) with unique walls/props — not only floor decals.  
5. **Frame silhouette pass** — scale, legs, cockpit glass dark, weapon blocks.  
6. **Movement weight** by Frame class + camera lag.  
7. **Impact VFX language** rewrite (dust/sparks/metal).  
8. Only then: mesh/asset pipeline if primitives still fail the trailer test.

---

## F. Feedback timeline (condensed)

| When | Ask | Outcome |
|------|-----|---------|
| Playtests | WASD unclear; AI suicide; static cam | Twin-stick; rival fixes; action cam |
| Feature brainstorm | Roguelike depth | Rift Run → Descent |
| Mech pivot | Dual arms, clones, upgrades | RF0–RF8 systems + lore |
| Lore | Low-tech military / high-tech imprint | LORE_WORLD Redline Sector |
| Post-RF8 | “Expected full visual overhaul” | Palette + cubes; **not enough** |
| Feel | Less slidey; no void; unique envs; Bo3; rare ring-out | Movement + Bay Pad + challenges + Bo3 |
| Crisis | “Completely broken” black screen | Cylinder cull diagnosis + cube decks |
| Now | Document systems + issues + visual gaps | This doc + SYSTEMS.md |

---

## G. Owner checklist (for the next play session)

- [ ] Run **local** `make CC=gcc && ./mirror_duel` (not an old AppImage)  
- [ ] Bay 7: hangar floor/walls/lights visible; two Frames visible  
- [ ] Descent Contact 1: Bay Pad concrete + grid + rim; both Frames readable  
- [ ] Confirm Bo3 pips (FIRST TO 2)  
- [ ] Confirm no accidental rim-out on Bay Pad  
- [ ] Note remaining “neon” or “void” moments with node # and screenshot  
- [ ] Rate mech weight 1–5 after A3 friction change  

---

## H. Doc ownership

Update this file when:

- A severity-S0/S1 visual issue is fixed or reopened  
- Vision pillars change  
- A playtest produces a new recurring complaint  

Do **not** mark S1 gaps Done based only on palette/copy changes — require a still that could pass a silent trailer test.
