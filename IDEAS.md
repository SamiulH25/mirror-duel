# Mirror Duel — Ideas & Brainstorm

> Living scratchpad. Not a commitment to build. Last updated: 2026-07-22.
> Solid platform (M0–M7 + Rift Run / music alpha). This file is for *what comes next*.
>
> **Build sequence (shipped / in flight):** [ROADMAP.md](ROADMAP.md) phases **P8–P13**.
> **Post-alpha direction (exploring):** [docs/RIFT_FRAMES.md](docs/RIFT_FRAMES.md) — mech loadout roguelike + clone pilots.

---

## Active thread: Rift Frames (mech descent × clones of you)

**Pitch:** Own the playtester “mech combat” feel inside a **low-tech military / high-tech imprint** world (**Redline Sector**). Gauntlet upgrades forge your frame; enemy contacts are drafts you don’t recognize; late floors fight like you; finale is **The Prime Draft** — equal weight.

**Why now:** Alpha already has Rift Run, run-brain, mutations, ghosts, dual-stick loadout vibes. This is a framing + systems elevation, not a greenfield genre reboot.

**Do not lose:** doppelganger soul, Shatter/scar ethics, “something was kept,” no ML jargon in Hub.

→ Full systems notes: **[docs/RIFT_FRAMES.md](docs/RIFT_FRAMES.md)**  
→ Lore (active): **[docs/LORE_WORLD.md](docs/LORE_WORLD.md)** — Redline Sector / Imprint Corps  
→ Lore (archived forge pass): [docs/LORE_KILN.md](docs/LORE_KILN.md)

---

## Prior thread: Facets of the Mirror × The Rift Remembers

**Core fantasy:** The rift doesn’t just train one rival — it *keeps versions of you*. Lore and systems are the same story told two ways: silhouettes you can fight, and atmosphere that proves the world noticed.

*Still fertile — may merge into Rift Frames as scarred hardpoints / Remembers beats. See also Facets section below.*

### Linked pitch
Every strong habit you show in a duel can crystallize into a **Facet** — a frozen snapshot of *how* you were fighting (not just weight file #N). The Hub’s chronicle and ambience react when facets exist: cracks, whispers, twin poses, glyph light. Fighting a facet is Rematch Past Self with a **personality label and diegetic reason**. Unlocking lore beats unlocks (or reveals) facets, and vice versa.

```
Play → habits tilt → Facet crystallizes (silent)
                  ↘ Rift Remembers beat (Hub atmosphere / whisper)
Facet duel ←———→ deeper memory unlock (pose, glyph, line)
Shatter = forget the live mirror; Facets may linger as scars (design choice TBD)
```

### Rival Archetypes — Facets (system)

| Facet (working names) | How it forms (sketch) | Fight feel |
|----------------------|------------------------|------------|
| **The Rush** | High dash-in + light spam near | Aggressive infighter |
| **The Long Arm** | Glaive / poke spacing dominant | Mid-range control |
| **The Camp** | Bow keepaway / charge habits | Spacing bully |
| **The Wall** | Heavy block + counter timing | Patient punish |
| **The Edge** | Ring-out pressure / cornering | Ruthless rim hunter |
| **Hollow Echo** | Early / weak snapshot | Clumsy almost-you |
| **Apex Scar** | First time you lose to APEX (or beat it) | Peak dread rematch |

**Implementation lean (when we build):** reuse snapshot MLP + optional “bias” toward scripted hybrid labeled by facet; Hub list grey→ember/mercury unlock; no ML UI — only names and silhouettes.

**Open questions**
- Do facets overwrite, or stack (collection)?
- Does Shatter wipe facets, leave scars, or ask?
- Cap at 3–5 visible facets so Hub stays clean?

### The Rift Remembers (presentation / lore)

Milestone-tied Hub moments, never walls of text:

| Beat | Trigger (sketch) | What you see / hear |
|------|------------------|---------------------|
| First crack | Facet #1 crystallizes | Floor glyph pulse; chronicle line shifts |
| Twin regard | Legend KINDLED + any facet | Hub twins angle toward each other |
| Whisper shelf | BLAZE or ECHO | Soft one-liner under brand (existing whisper tech) |
| Memory duel invite | Facet ready + idle on Hub | Secondary CTA glow: “Face the Rush” |
| Becoming | INFERNO meets APEX once | Ambient scene; optional silent echo round |
| Scarred rift | Shatter after facets exist | Hub darker; facets remain as “ghost plates” |

**Rule:** Lore never explains the neural net. It only says the rift *kept something*.

### Why they belong together
- Archetypes without Remembers = feature list of ghosts.
- Remembers without Archetypes = pretty Hub with nothing to *do*.
- Together: **collectible dread** + **place that feels alive**.

### Tiny vertical slice (if we prototype later)
1. Detect one habit tilt → spawn facet “The Rush.”
2. Hub: Remembers beat + “Face the Rush.”
3. Fight frozen snapshot with Rush label / plating tint.
4. After win/loss: one whisper. Stop.

---

## Other ideas (backlog — not linked yet)

### A. Rift Trials
Hub playlist of 3–5 best-of-1 challenges (ring-out only, finisher wins, asymmetric kits, survive APEX timer). Instant “modes” content; reuses arena + weapons.

### B. Weapon Mastery
Per-arm titles + one extra finisher variant or idle VFX. Wins-with-weapon gates. Four mini-careers inside the four kits.

### C. Clash Calendar / Daily Mirror
One rotating modifier per day (low gravity dash, mirrored input for one round, double meter). Keeps the Hub feeling fresh without a live-ops team.

### D. Spectator Ghost
After a match, optional “watch the facet replay” of the last 10 seconds of the decisive round — no full replay system; just a short highlight reel for sharing / pride.

### E. Dual Voice of the Rift
Two Hub narrators as text color only: Ember (your legend) vs Mercury (the mirror). Same chronicle line, two tones depending on who “speaks.” Cheap, flavorful.

### F. Arena Seasons (visual only) — *superseded / folded into Arenas thread below*
Same-geometry skins still useful as a cheap layer on top of real layouts.

### G. Wager the Edge
Optional pre-match stake: lose a cosmetic plating glow for the bout; win and the Hub remembers a hotter ember. Risk/reward without economy.

### H. Teach / Break
Training-ish bout where the mirror is locked to *only* copying one verb (dash, block, heavy). You practice the counter; clears a small Hub checkmark. Bridges Trials + Facets.

---

## Active thread: Arenas — levels with teeth

**Pitch:** One circular disk was the right *prototype*. Content-rich Mirror Duel wants **a small set of authored pits** that change spacing, ring-out rules, and spectacle — still Obsidian Rift family, not random Unity maps.

**Fantasy:** The rift doesn’t always open the same wound. Sometimes it cages you. Sometimes it eats the middle. Sometimes the floor is honest and the void is everywhere.

### Design pillars
1. **Readable in one glance** — silhouette of the floor tells you the threat (rim / hole / wall).
2. **Ring-out stays sacred** — death into void is still the trailer moment; layouts remix *how* you get there.
3. **Weapons ask different questions per pit** — Bow loves open sightlines; Shield loves chokes; Glaive loves lanes; Blades love islands.
4. **Facets & Remembers can bind to places** — “The Edge was born on the Spire”; Hub backdrop swaps to last arena fought.

### Layout kit (building blocks)
| Block | Feel | Notes |
|-------|------|--------|
| **Open disk** (current) | Pure edge pressure | Keep as “Classic Rift” |
| **Outer walls** | Cage match; less ring-out, more KO | Walls can shatter / crack for Remembers juice |
| **Inner holes / wells** | Soft interior death; mid-control matters | Donut, twin pits, crescent bite |
| **Pillars / shards** | Soft cover, dash routes, bow angles | Breakable optional later |
| **Height / steps** | Angled top-down already; low risers for juice | Avoid full 3D platforming |
| **Narrow bridges** | High-stakes crossings | Great for Trials + Edge facet |

### Arena roster (working names)

| Arena | Geometry | Combat fantasy | Remembers / Facet hook |
|-------|----------|----------------|------------------------|
| **Classic Obsidian** | Open disk, void rim | Baseline Mirror Duel | Default Hub backdrop |
| **The Cage** | Disk + high outer walls, no (or rare) ring-out | Slugfest; finishers matter | Walls spiderweb-crack when a facet crystallizes |
| **Hollow Crown** | Donut — big center well + outer rim | Don’t get stuffed mid; edge still kills | Mercury loves the hole; Rush dies here often → facet tint |
| **Twin Moats** | Two offset pits inside a wide ring | Diagonal spacing puzzle | Bow Camp thrives; Long Arm owns lanes |
| **Shard Garden** | Open floor + 3–5 obsidian pillars | Line-of-sight / dash weave | Pillars glow ember/mercury after clashes |
| **Spire Walk** | Thin ring + 2–3 bridges over void | Every dash is a bet | Natural home of **The Edge** facet |
| **Flooded Shelf** | Walls + shallow “safe” inner pool that slows | Mobility tax; wall-splats | Visual season + soft terrain |
| **Eclipse Well** | Walls outside *and* a center hole | Cage + interior death | Late unlock; dread Remembers scene |

### Terrain / obstacle flavors (mix-ins, not whole maps)
- **Slick plates** — longer slide after knockback (ring-out assist).
- **Ember vents** — periodic updraft; dashes float farther for a beat.
- **Mercury fog columns** — brief soft aim blur inside (fair to both).
- **Cracked panes** — walkable until heavy/finisher; then hole opens mid-round (Remembers drama).
- **Push walls** — slow inward closing walls for a Trial only (timed claustrophobia).

### Progression / select (keep Hub clean)
- **Duel:** pick arena after armory *or* “Rift’s Choice” (random unlocked).
- **Unlock gates:** Legend stage, facet born there, or clear a Trial on that pit.
- **Hub:** last-fought arena faintly visible behind twins (Remembers continuity).
- **Facets:** optional “home arena” bias when challenging them.

### Tech lean (when we build — not now)
- Data-driven `ArenaDef`: collision masks / signed distance / hole circles + wall segments; same fighters & weapons.
- Ring-out = leave walkable SDF or fall into hole volume.
- Start with **Classic / Cage / Hollow Crown / Spire Walk** (four readable extremes).

### Open questions
- Random arena every match, or player pick?
- Can walls ever allow ring-out (breakaway sections)?
- Do holes count as “ring-out” cinematically (same fall VFX) or a distinct “into the well” camera?
- Should the live MLP obs get arena flags (distance-to-hole) so the mirror learns pits — or keep learning arena-agnostic at first?

### Links to other threads
- **The Edge** facet almost *requires* Spire / Classic.
- **Trials** are free content once layouts exist (“Bridge only kills,” “Center well forbidden”).
- **Remembers** gets free spectacle: new glyphs per arena, Hub skybox/floor swap.
- **Arena Seasons (F)** becomes material skins *on* these layouts (Ash Cage, Flooded Crown).

---

## Fresh brainstorm (keep going)

### I. Facet Fusion (danger)
Fight two facets in sequence (Rush then Camp) without Hub return — a mini gauntlet. Losing mid-way still crystallizes “you cracked.” Ties hard to Remembers (rift storm VFX between rounds).

### J. The Unfinished
A facet that never fully formed (quit mid-match, or Shatter mid-awakening). Glitched mercury plating, incomplete name (“——— RUSH”). Remembers beat: the rift hates gaps.

### K. Letter from Tomorrow
Rare Hub whisper that quotes a *future* facet title you don’t have yet (“When you become The Edge…”). Pure lore foreshadow; unlocks nothing until earned. Creepy, free.

### L. Shared Armory Memory
Weapons you’ve beaten an APEX with get a mercury nick on the select card. Facets prefer those arms when challenged. Content = card art + AI loadout bias.

### M. Silence Round
One Remembers-triggered round with audio bed muted and heavier hitstop — “the rift is listening.” Spectacle rule, not a mode.

### N. Rival Portrait Wall
Hub background slowly fills with small mercury masks for each facet defeated. Shatter can crack the wall but not erase it. Collection fantasy without a menu grid of stats.

### O. Ember Pilgrimage
After INFERNO, a one-time Hub path: walk the twins to the rim (no combat) → jump cut into a single duel vs Apex Scar. Ceremony as content.

### P. Living Floor
Mid-match the arena *gains* a hole or drops a bridge after a Remembers threshold (e.g. first KO of the match). Same bout, new geometry — teaches adaptation; scary with a learning mirror.

### Q. Mirror-Only Hazards
Hazards that only punish the mercury twin until Awakening ≥ ECHO (rift “tests” the copy). Flip after ECHO: hazards punish both. Lore = the rift playing favorites.

### R. Wall-Run Dash (Cage only)
In walled arenas, dash into wall → short run / rebound. New movement verb gated by layout so Classic stays pure.

---

## Guaranteed hits (generic, almost always worth it)

Proven “game feels finished” features. Less weird Mirror Duel invention — more industry staples that players expect and enjoy. Stack these when we want safe scope.

### G1. Practice Mode / Dummy Mirror
Immobile or scripted rival on Classic: record / playback your own inputs, infinite HP toggle, reset positions. Every fighter ships this. Teaches weapons without stakes; zero lore required.

### G2. Best-of toggle + Round settings
Best of 3 / 5 / 7, optional time limit, HP scale (Normal / Tank). One settings row on Hub or pre-Duel. Instant replayability for different moods.

### G3. Combo / Move list in pause
Per-weapon guide: Light / Heavy / Finisher blurb + input line. Pause → Moves. Players forgive a lot when they can look this up mid-fight.

### G4. Rematch stickiness
Match Over defaults focus on **Rematch**; hold a button for Hub. Winner/loser side stick. Reduces menu friction — the #1 silent killer of “one more round.”

### G5. Juice & accessibility toggles
Shake intensity, flash reduce, stronger ember/mercury shape language, screen effects scale. Mute already exists — these say “we respect your setup.”

### G6. Photo / Showcase mode
Free camera on Hub twins or frozen post-KO pose; hide HUD; screenshot. Cheap vanity; shares the art you already have.

### G7. Win / loss results card
Big readable result, round pips, weapon icons, Legend & Awakening titles — then actions. Polished **results card** makes every match feel like an event.

### G8. Tutorial bout (skippable)
60–90s: move, dash, light, heavy, block, finisher, rim warning. One-time profile flag. Veterans skip from Hub.

### G9. Volume sliders
Separate bed / hits / UI (mute is binary today). Five minutes of work, forever gratitude.

### G10. Controller rumble
Hit / KO / ring-out pulses when a pad is present. Makes gamepad feel first-class.

### G11. Swap arms rematch
One-click asymmetric flip (you get what they had). Guaranteed novelty beside Rematch.

### G12. Quiet player stats
Matches, win rate, favorite weapon, ring-outs — Hub inspect only, never mid-fight, never ML jargon.

### G13. Credits + splash replay
Rewatch boot / short cinematic loop from Hub. Makes the build feel like a *release*.

### G14. Display settings
Fullscreen, resolution, vsync beside Controls. Boring. Required.

### How these pair with spicy threads
| Safe hit | Pairs with |
|----------|------------|
| Practice | Teach/Break, weapon mastery |
| Results card | Remembers whisper after big wins |
| Tutorial | First facet unlock after tutorial clear |
| Pre-Duel sheet | Arena pick + best-of on the same screen |
| Photo mode | Portrait Wall / Hub twins |

---

## Parking lot / rejects (for now)
- Multiplayer / ranked
- Full campaign chapters with cutscene cinema
- Deep RPG trees / shops
- Showing sync %, loss curves, sample counts

---

## Next brainstorm prompts
- How many facets max before the Hub feels crowded?
- Shatter ethics: forget everything, or keep scars?
- Should Remembers ever *force* a fight, or only invite?
- Which vertical slice first: Rush facet, or Portrait Wall + whisper only?
- Arenas: player pick vs Rift’s Choice? Four-layout MVP = which four?
- Holes = same ring-out cinema, or distinct “well fall”?

*Add dated bullets below as we keep talking.*

### Session log
| Date | Note |
|------|------|
| 2026-07-20 | Linked (1) Facets / Archetypes with (4) Rift Remembers; parked Trials/Mastery; added Fusion, Unfinished, Letter, Portrait Wall, Pilgrimage, etc. |
| 2026-07-20 | **Arenas thread:** walls, inner holes, pillars, bridges; roster (Cage, Hollow Crown, Spire Walk…); terrain mix-ins; links to Edge / Trials / Remembers; P–R follow-ons. |
| 2026-07-20 | **Guaranteed hits (G1–G14):** practice, best-of/settings, movelist, rematch UX, a11y, photo mode, results card, tutorial, volumes, rumble, arm-swap, quiet stats, credits, display settings. |
| 2026-07-20 | Folded into **ROADMAP.md** phases P8–P13 with locked decisions, deliverables, parallel splits, exit criteria. |
