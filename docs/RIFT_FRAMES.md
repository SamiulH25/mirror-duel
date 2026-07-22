# Rift Frames — Design Notes (living)

> **Working / transition title: Mirror Duel: Redline Sector** (RF8 lock). Evolves Mirror Duel’s alpha into a **mech loadout roguelike** whose enemies are **clones of you** — revealed late, paid off at the finale.
>
> Status: **RF0–RF8 sealed** + **1.4 modular mech overhaul** (code/tests complete; playtest verification ongoing). Last updated: 2026-07-22.
>
> Parent fantasy still applies: lore never explains the neural net; the rift *kept something*.
>
> Related: [IDEAS.md](../IDEAS.md) · [ROADMAP.md](../ROADMAP.md) · lore: [LORE_WORLD.md](LORE_WORLD.md) (active) · [LORE_KILN.md](LORE_KILN.md) (superseded) · phases: [RF_PHASES.md](RF_PHASES.md) · systems: [SYSTEMS.md](SYSTEMS.md) · issues/gaps: [ISSUES_AND_VISION_GAPS.md](ISSUES_AND_VISION_GAPS.md) · `src/riftrun/`

---

## 0. Working lore (Redline Sector)

**Tone lock:** low-tech **military** on the surface · high-tech **imprint science** underneath.  
Full pack: [LORE_WORLD.md](LORE_WORLD.md). (Forge/Kiln pack archived in [LORE_KILN.md](LORE_KILN.md).)

| Layer | Name |
|-------|------|
| World | **Redline Sector** (Rift = fault under the dome) |
| You | **Sortie Operator** · PVT → CPL → SGT → WO → LT |
| Mechs | **Frames** · Twin Hardpoints · **Hard-Swap** (mid-fight arm change) |
| Enemies | **Sortie Contacts** → **Echo Copies** · finale **The Prime Draft** |
| Palette | **Hot trace** (dirty amber) / **Cold copy** (gray-green fluorescent) — see §0b |
| Authority | **Imprint Corps** · BRD-14 — field-test templates; recover frame; classify pilot |
| Scars | Imprint Scars · Dropped Kit · Purge Echo Line |

Alternates on file: **Exclusion Zone Nine**, **Dead Reach**.

### 0b. Visual spine (post-RF8 art pass)

**Lock:** gritty low-tech mech combat — surplus olive / rust / dirty amber / fluorescent tube wash.  
**Ban:** arcade cyan, lava-orange neon, glowing nexus orbs, capsule+orb fighter silhouette, brand bloom.

| Surface | Treatment |
|---------|-----------|
| Frames | Modular procedural assembly — 10 slots, 4 leg silhouettes, dual weapons (`mech_render.c`) |
| Palette | Shared `src/render/palette.h` (`MD_COL_*`) |
| Arenas | Weld seams, grit cubes, oil shafts — not energy wells |
| HUD / Bay 7 | Corps stencil / paperwork olive-amber; rival bars are cold steel-green |

---

## 1. North star

**One-liner:** You’re forging a better machine through a gauntlet… until you realize every pilot you killed was a draft of you, and the end is the draft that kept everything you taught it.

**Player promise:**
- Mech / loadout fantasy (dual arms, upgrades between nodes)
- Twin-stick combat that already feels “mech” to playtesters
- A mystery that becomes horror/respect when behavior converges
- Final boss ≈ fighting yourself (kit + habits + run upgrades)

**Not the promise:** Armored Core checklist (shops, weight spreadsheets, multiplayer, ranked).

---

## 2. Why this path

| Signal | Response |
|--------|----------|
| Playtester: “feels like mech combat” | Own loadout + frame fantasy without discarding the doppelganger |
| Alpha has Rift Run + learning rival + mutations | Re-skin and deepen; don’t rewrite the combat sandbox first |
| Unique hook vs generic mech indies | Clones that learn *you*; finale is identity, not HP sponge |

---

## 3. Relationship to Mirror Duel (alpha)

| Keep | Elevate / reframe |
|------|-------------------|
| Learning rival / run-brain | “Enemy pilots” that are incomplete → faithful clones |
| Rift Run nodes + mutation draft | Hangar between sorties; mech upgrades as run currency |
| Mutations (Lip Law, Twin Vein, …) | Blacksite frame mods |
| Ghosts | Salvaged clones from cleared runs |
| Past Self / Facets | Abandoned loadouts / scarred hardpoints the rift kept |
| Ember / mercury palette | **Hot trace** / **Cold copy** (live vs imprint) |
| Hub duel / practice | Bay 7 sparring floor outside the Descent |
| Shatter ethics | **Purge Echo Line** — wipe live copy; Imprint Scars remain |

**Working product framing:** **Descent** (today’s Rift Run) is the headline mode; Bay 7 is a thin briefing shell. Gym verbs (Duel / Past Self / Facets / Fusion / Trials / Practice) are deferred from primary nav until post-RF8 — see [RF_PHASES.md](RF_PHASES.md).

**Name (RF8 lock):** **Mirror Duel: Redline Sector** — binary / package stay `Mirror Duel`; world + codename = Redline Sector. Full rebrand away from Mirror Duel deferred.

---

## 4. Run fantasy (acts)

### Act I — “Other pilots” (nodes 1–3)
- Opponents feel like distinct aces: paint, callsigns, slightly wrong kits
- Mildly reactive AI; easy to read as “the game’s pilots”
- Player upgrades the mech; no identity hints

### Act II — “Uneasy familiarity” (nodes 4–6)
- Enemies adopt *your* tells: dash rhythm, bow kiting, shield bait, swap timing
- Diegetic UI only (“pattern lock”, “echo interference”) — never learning jargon
- Visual bleed starts soft (coolant tint, plating rhyme)

### Act III — “The hangar remembers” (nodes 7–8)
- Silhouette and callsign drift toward yours
- Reform SFX / glyph flicker matches the player
- Optional one-frame pilot ID match for attentive players

### Finale — “Equal weight” (node 9 · RF5)
- Boss inherits **your chosen run build** (Frame / hardpoints / Systems / Blacksite)
- Boss fights with **your habits** (run-brain at max fidelity) + Hard-Swap
- Fair mirror match — difficulty from sameness, not inflated stats
- Dropped Kit (abandoned mid-run loadout) deferred

### After clear
- First clear: *They were not contacts. They were drafts.*
- Ghost titled from the run; loadout + weights filed for Bay 7 / Face Ghosts
- Clears counter + Field Strip Systems unlock stay Descent-tied
- Remembers whisper / Hub scar — invite only on Bay 7 (RF6 Imprint Scar shelf)

---

## 5. Mech systems (1.4 lock)

### Persistent vs run-scoped (deliberate vision change)

| Layer | What | Persists? |
|-------|------|-----------|
| **Garage blueprints** | Owned parts + saved pre-run build | Yes — `profile.md` |
| **Field Strip salvage** | Temporary part swaps mid-Descent | No — lost on fail/abort |
| **Blacksite mods** | Laws / kits / imprint | Run only |
| **Clear filing** | One salvaged part → blueprint | Yes — once per clear |

RF6 originally said “no permanent blueprints.” **1.4 supersedes that:** blueprints are the Garage inventory; salvage is still temporary until filed.

### Build slots (10)

Head · Core · Arms · Legs · Generator · Booster · FCS · Left Weapon · Right Weapon · Support Unit.

Leg architectures: **biped**, **reverse-joint**, **quadruped**, **tank** — distinct movement tuning and silhouettes.

### Run-scoped upgrades (primary dopamine)
Draft between nodes — not a permanent power shop:

| Slot | Examples | Notes |
|------|----------|-------|
| **All modular slots** | Parts catalog in `parts.c` | Field Strip swaps; Garage confirms pre-run |
| **Blacksite mods** | Laws / kits / imprint (Silence, Echo Flood, …) | Bay Draft; dangerous rule flips |

**RF3 schedule:** after clears 1/3/5/7 → Field Strip; after 2/4/6/8 → Bay Blacksite; node 9 = Prime. Run loss clears active save.

### Mid-fight weapon / arm swap
- **Hard-Swap (RF2):** 0.55s open-frame strip — crawl only, no fire/block/dash, **+40% damage taken**
- Cancel with a second `Q`/Y during open (short cool, no flip); commit costs meter + 1.6s cool
- Twin can learn panic-swap timing from demos/obs (open-frame + `MD_BTN_HARD_SWAP`)
- Commitment > free swap spam; Split Load default (Blades/Shield, Bow/Glaive)

### Meta-progression (if any)
Prefer **cosmetic / hangar lore / starting blueprint** over “win more.”
Greedy OP run builds should make a **nastier finale** — tension, not only reward.

---

## 6. Clone fidelity ramp

Early nodes = **bad clones** (incomplete mirrors, wrong habits, weaker kits).  
Late nodes = **convergence** (style lock on the player).  
Finale = **equal weight**.

**RF4 ladder (shipped):**

| Band | Nodes | Learn / trust | Kit | Callsign | Cold-copy |
|------|-------|---------------|-----|----------|-----------|
| Act I | 1–3 | damp / script floor | random wrong | Corps stamps (`R-7/RIM`…) | light polymer |
| Act II | 4–6 | habit rhyme | off-hand / counter | habit verbs (`R-7/RUSH`) | mid sheen |
| Act III | 7–8 | high imprint | active hardpoint | `BRD-7`→`B-07` | paint drift + silhouette |
| Prime | 9 | max | **full run build** (RF5) | `B-07/PRIME` | full + dogtag flash |

**Rules:**
1. Never say “clone” in Hub until after first clear (or a deliberate late whisper).
2. Show behavior → silhouette → name; don’t lore-dump.
3. Copy *style*, not frame-perfect cheats (same fairness bar as current rival).
4. Upgrading *is* teaching the final boss.
5. One honest late tell is enough for attentive players.
6. Ghost titles name the *sortie* (`Split-Load Clear`), not the pilot.

**RF5 finale (shipped):** equal-weight Prime — Frame + L/R hardpoints + Systems + Blacksite stamps; rival Hard-Swap; first-clear *"They were not contacts. They were drafts."*; briefing-chamber lighting + dogtag flash; after-action ghost files loadout for Bay 7.

---

## 7. Locked-for-now decisions

| Topic | Decision |
|-------|----------|
| Genre lean | Mech loadout roguelike **with** doppelganger soul |
| Headline mode | Gauntlet / Descent (today’s Rift Run elevated) |
| Finale | Equal-weight mirror of **player’s run build + habits** |
| Lore rule | Still never explain the neural net |
| Scope ban (unchanged) | No multiplayer, ranked, shops, sync UI, full cinematic campaign |
| Combat sandbox | Evolve current twin-stick arena; don’t reboot movement from zero |

---

## 8. Open questions (archived — RF8 decisions)

| Question | Decision (RF8) |
|----------|----------------|
| Keep title **Mirror Duel** or rebrand? | **Mirror Duel: Redline Sector** transition title; hard rename deferred |
| Dual-arm from run start, or unlock mid-descent? | Split Load from armory / run start (RF2) |
| Heat / weight systems? | Skip for now (post-RF8) |
| How much Hub “gym” remains? | Deferred — Bay 7 Descent-first until post-RF8 |
| Facets vs mech scars? | Imprint Scars (invite-only) + Facet code kept |
| Permanent blueprints? | **Yes** — Garage + one-per-clear salvage filing (1.4); RF6 “none” superseded |
| First vertical slice order? | Done RF1→RF7; RF8 sealed balance/package |

---

## 9. Prototype slices (when we build)

Ordered for learning, not production polish — **all landed RF1–RF5:**

1. **Dual-arm loadout** on current fight (L/R hardpoints + Hard-Swap).
2. **Hangar draft** between existing Rift Run nodes (frame / arms / Systems / Blacksite).
3. **Fidelity ladder** — node index raises “play like the player” pressure; early foes stay dumb/wrong.
4. **Finale spawn** = player build + max fidelity; no stat inflation.
5. **Reveal polish** — paint, callsign, whisper, dogtag flash — after the fight feels right.

---

## 10. Session log

| Date | Note |
|------|------|
| 2026-07-22 | Playtester: combat feels mech-like. Explored hard mech pivot vs “mirror mechs.” |
| 2026-07-22 | Locked interest: mech roguelike upgrades + unknown clone pilots + finale ≈ you. |
| 2026-07-22 | This doc created; Rift Run + run-brain treated as the technical spine. |
| 2026-07-22 | Composer lore pack → [LORE_KILN.md](LORE_KILN.md); Obsidian Kiln set as working canon. |
| 2026-07-22 | World rewrite: drop forge myth → military/science. [LORE_WORLD.md](LORE_WORLD.md) **Redline Sector** is active canon candidate. |
| 2026-07-22 | **RF0 done:** Bay 7 Descent-only primary nav; [RF_PHASES.md](RF_PHASES.md) index (RF0–RF8 + S3 API / loadout sketch + S5 music feeling map). Gym modes deferred, code kept. |
| 2026-07-22 | **RF1 done:** Ugly vertical slice — 4-node Descent (Contact×2 → Draft Tease → Prime); dual-arm + Hard-Swap stub (`Q`/Y); one Field Strip hangar (Frame/Arm); fidelity ramp by node; Redline whispers/callsigns; cold-copy rival tint. `MD_RIFTRUN_NODES=4` temporary until RF3. |
| 2026-07-22 | **RF2 done:** Hard-Swap depth — 0.55s open / 1.4× vuln / cancel / meter+CD; Split Load pairs; laminated loadout HUD + telegraphs; field-strip VFX; Hard-Swap logged in demos/obs (`MD_BTN_HARD_SWAP`, NN input 42). Hangar economy still RF3. |
| 2026-07-22 | **RF3 done:** Full 9-node Descent; Field Strip (Frame/Hardpoint/Systems) on odd clears + Bay Blacksite on even; `systems_mask` + loadout persisted on `saves/riftrun/active.md`; Frame stats + Systems apply at fight init; Silence/Echo Flood imprint blurbs; Corps stamp draft UI. Loss drops run gear. |
| 2026-07-22 | **RF4 done:** Clone fidelity Acts I–III — node bands 1–3 / 4–6 / 7–8 (+ Prime 9); damp+wrong kits → habit rhyme → callsign/silhouette converge; contact naming tables; sortie-name ghosts; Pattern match / Imprint bleed / Callsign match radio-static; cold-copy ramp + paint drift. No reveal spoilers (RF5). |
| 2026-07-22 | **RF5 done:** Prime Draft finale — full run-build clone (frame/hardpoints/systems/stack) at equal weight; rival Hard-Swap; max fidelity; pre-boss/finale/first-clear whispers (*They were not contacts. They were drafts.*); briefing-chamber lighting + dogtag flash; after-action ghost files loadout. Dropped Kit deferred. |
| 2026-07-22 | **RF6 done:** Bay 7 shell — dogtag board + after-action terminal; Descent CTA primary; Imprint Scar invite-only; Purge Echo Line procedure (live wipe, scars remain); muddy hangar / locked lab door; hot-trace player vs cold-copy twin + wall ghosts. No gym restore. |
| 2026-07-22 | **RF7 done:** World presentation — Descent arena skins (surplus hazard tape → clean-room strips by node); Frame pauldrons/chest/hip/hardpoint silhouette; Abort Sortie + CONTACT CLOSED / OPERATOR HOLDS copy; Contact Clock; Corps `MD_SFX_RADIO` on whispers; Hard-Swap + Descent KO camera juice. Trailer still reads military mech range. |
| 2026-07-22 | **RF8 done:** Seal — mutation seasonality; ghost rematch as **Echo Copies**; crash-resume atomic+clamp; fidelity fairness (trust/aim snap caps); Hard-Swap + first-dogtag onboarding; version **1.3.0 / Redline Sector**; title lock **Mirror Duel: Redline Sector**; package AppImage + zips. |
| 2026-07-22 | **Feel pass:** less slidey move (accel/friction ↑); Descent defaults to **solid Bay Pad / Cage** (no void rim); void only on **Open Fault** challenge; per-node randomized LAW challenges by Act; Descent **Bo3** default (Contact Clock / Twin Vein → Bo1). |

*Append dated notes here as we decide things — prefer short bullets over rewriting history.*
