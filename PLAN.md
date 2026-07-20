# Mirror Duel — Implementation Plan

> Living document. Update as we ship slices and change decisions.
> Last updated: 2026-07-19

## 0. North star

**Player-facing:** A stylish 1v1 arena fighter where you duel a doppelganger that gets scarily good at *your* habits. Trailer-first visuals (Obsidian Rift). Multiple weapons. Combat must feel great even if you never notice the learning.

**Under the hood:** raylib + hand-rolled C MLP. Imitation learning between rounds. Persistent rival weights. No traditional game engine. No PyTorch.

**Priority order when tradeoffs appear:**
1. Fun / juice / readability
2. Visual spectacle
3. Weapon variety that changes decisions
4. Rival actually learning (real net, not fake difficulty)
5. Code elegance

---

## 1. Locked decisions

| Decision | Choice |
|----------|--------|
| Language | C (C11) |
| Window / render / input / audio | raylib |
| Brain | Hand-rolled MLP in C (no ML framework) |
| Perspective | Angled top-down arena fighter |
| Art spine | Obsidian Rift (ember you vs mercury rival) |
| Learning UX | Character progression, not meters / jargon |
| Persistence | Local weight file per profile / rival |

## 2. Open decisions (resolve while building)

| ID | Question | Default for now | Resolve by |
|----|----------|-----------------|------------|
| D1 | Ring-out | Instant round loss + fall VFX | After first arena feels good |
| D2 | Move model | Analog-friendly 360° move + dash impulse | M1 |
| D3 | Special | Per-weapon finisher, not a global button | M3 |
| D4 | Sync formula | Hidden; drive visual “awakening” only | M4 |
| D5 | Weapon count at launch | 4 weapons | M3 |
| D6 | Weapon select | Pre-round pick; mirrored weapon on rival | M3 |
| D7 | Build system | CMake + system/raylib or fetch | M0 |
| D8 | Target platform | Linux first (dev machine); keep portable | M0 |

---

## 3. Player fantasy & feel pillars

### Fantasy
Fight yourself. Outgrow yourself. Or get erased by the you that learned faster.

### Feel pillars (test every feature against these)
1. **Weight** — hits connect with hitstop; dashes commit
2. **Clarity** — always know who is who, what is unsafe, what just hit
3. **Expression** — weapons change how you move and threaten
4. **Spectacle** — KO, clash, ring-out, and awakening all look intentional
5. **Rival dread** — improvement is felt in behavior + silhouette, not UI

---

## 4. Core gameplay loop

```
Boot splash → Main Menu (Rift Hub)
    → Duel → Weapon select → Stare-down
    → Round fight → KO / ring-out cinematic
    → Between-round: rival reforms + silent MLP update
    → Best of 5 → Match end → save weights + chronicle
    → Rematch / Past Self / Change arm / Return to Hub
```

### Win conditions
- Deplete rival HP → round win
- Knock rival off rift edge → round win (spectacular)
- Best of 5 wins match

### Resources (keep simple)
- HP (shown primarily as armor damage / shell integrity)
- Stamina or dash charges (optional; start with cooldown-only dash)
- Weapon-specific meter for finisher (fills on hit / damage)

### Progression fantasy (M7+)
You and the mirror climb the same rift. Ember earns a **Legend** (your scars / wins). Mercury earns **Awakening** (its plating). Neither shows numbers or ML jargon — only silhouette, title, and hub atmosphere.

---

## 5. Combat design

### Shared verbs (all weapons)
| Verb | Input (default) | Notes |
|------|-----------------|-------|
| Move | WASD / left stick | Acceleration + max speed; weapon may alter |
| Dash | Shift / face button | I-frames short or none; strong commit |
| Light | J / east button | Fast, low reward |
| Heavy | K / west button | Slow, punishable, big juice |
| Block | L / left trigger | Hold; chip or stamina drain later |
| Finisher | Space / special | Needs meter; unique per weapon |

### Combat values (starting targets — tune constantly)
- Tick rate: 60 Hz simulation
- Hitstop: 4–10 frames on lights, 10–16 on heavies
- Dash duration: ~12–18 frames
- Hurtbox: capsule; attack: short-lived oriented boxes/arcs
- Team: player vs rival only (friendly fire off)

### Spacing model
Arena radius fixed. Edge pressure matters because ring-out is real. Weapons with reach own mid-range; rush weapons own after-dash.

---

## 6. Weapons (launch set: 4)

Rival always uses **the same weapon you picked** this match (true mirror). Later mode: asymmetric weapons optional.

### W1 — Ember Blades (dual short blades)
- **Fantasy:** Aggressive infighter; your default “hero” kit
- **Light:** Quick left-right slashes
- **Heavy:** Cross slash with wide arc
- **Dash:** Slightly longer; can cancel into light
- **Finisher:** Twin spiral rush
- **Learning signature:** Rival copies your dash-in timing first

### W2 — Rift Glaive (polearm)
- **Fantasy:** Mid-range control; poke and sweep
- **Light:** Thrust (long, thin)
- **Heavy:** 180° sweep (turns foe toward edge)
- **Dash:** Shorter; safer recovery
- **Finisher:** Vault strike / pull-in
- **Learning signature:** Rival learns your preferred poke rhythm

### W3 — Cinder Bow (ranged + step)
- **Fantasy:** Keepaway and punish; still melee-adjacent
- **Light:** Quick shot (projectile, limited ammo recharge)
- **Heavy:** Charged bolt (move slow while charging)
- **Dash:** Side-step with brief aim assist disable
- **Finisher:** Rain of embers (telegraphed AoE)
- **Learning signature:** Rival mirrors camp angles / charge habits
- **Risk:** Projectiles complicate MLP obs — include projectile state in vector

### W4 — Mercury Shield (sword + barrier)
- **Fantasy:** Counter-punch; bait and boom
- **Light:** Shield bash
- **Heavy:** Guard-break stab
- **Block:** Stronger / reflects chip into meter
- **Finisher:** Mirror guard → blast
- **Learning signature:** Rival learns to hold block when you over-swing

### Weapon architecture
```
WeaponId → WeaponDef {
  move_speed_mul, dash_mul,
  light/heavy/finisher AttackDef[],
  block_profile,
  vfx/sfx ids,
  anim set id
}
```
Fighter holds `WeaponId`; attacks are data-driven. No hard-coded spaghetti per weapon beyond defs + VFX hooks.

---

## 7. Visual design (implementation mapping)

### Stage — Obsidian Rift
- Circular stone platform, cracks with ember/cyan glow
- Soft angled ortho / perspective camera (not pure top-down)
- Background: void + floating shards (parallax, cheap)
- Ring edge: glow + particle suck into rift

### Characters
- Same body silhouette; material swap (ember vs mercury)
- Damage = armor chunks / shell cracks (HP readability without fat bars)
- Awakening stages (0–3): plating completeness, idle sharpness, VFX intensity

### Juice (must-ship list)
- [ ] Hitstop + camera punch
- [ ] Distinct hit sparks (ember vs cold)
- [ ] Dash smears / afterimages
- [ ] Clash flash when attacks overlap
- [ ] KO slow-mo
- [ ] Ring-out fall
- [ ] Between-round rival reform

### UI (minimal)
- Thin HP arcs or armor icons
- Weapon icon + finisher meter
- Round pips
- No sync %, no loss graphs

---

## 8. Rival learning system

### Philosophy
Real network. Invisible presentation. Behavior + awakening art carry the fantasy.

### Observation vector (v1 sketch)
Normalize everything ~[-1, 1] or [0, 1].

- Relative position (x, y) and velocity
- Facing / aim angle (esp. bow)
- Own HP, rival HP
- Distances to edge
- Cooldowns / meter
- Block held
- Weapon one-hot
- Active projectile summary (if any)
- Short action history (last 4–8 player actions) optional

### Action space (v1)
Discrete multimodal head or flat softmax over:
- Move: 8-way + idle (or separate move vector regress + button classify)
- Buttons: light, heavy, dash, block, finisher (mutual exclusion rules in env)

**Prototype choice:** discrete 8-way move + one button class per tick (simplest for hand-rolled backprop). Revisit if feel suffers.

### Training
1. During round: ring buffer of `(obs, player_action)` every N ticks
2. On round end: mini-batch imitation (cross-entropy / MSE) for K steps
3. Optional tiny outcome nudge later (reward for damage dealt) — **not required for M4**
4. Save weights after match

### Network shape (start tiny)
- Input dim ~32–64
- Hidden: 64 → 64 (ReLU)
- Output: action logits
- SGD or Adam-lite hand-rolled; fixed LR; clip grads

### Awakening mapping
Map running imitation accuracy / match count → art stage 0–3. Never show the number.

### Player controls over learning
- **Shatter Rival:** wipe weights + dramatic VFX (costly / confirm)
- **Rematch Past Self:** fight frozen snapshot (optional M5+)

---

## 9. Technical architecture

### Repo layout (proposed)
```
Neural Net Game/
  PLAN.md
  CMakeLists.txt
  README.md
  assets/
    textures/ shaders/ sfx/ fonts/
  src/
    main.c
    core/          # game loop, time, config
    render/        # camera, stage, VFX, UI
    fight/         # entities, physics-lite, combat
    weapons/       # defs + attack spawning
    rival/         # policy inference
    nn/            # MLP, train, serialize
    util/          # math, rng, arena allocator
  tools/           # optional asset helpers
```

### Module responsibilities
| Module | Owns |
|--------|------|
| `core` | Init raylib, fixed timestep, scene state (menu/fight/result) |
| `fight` | Fighters, hitboxes, HP, round rules, edge |
| `weapons` | Data defs, spawn attacks, weapon select |
| `render` | Draw order, shaders, juice, cinematics |
| `nn` | Tensor ops, MLP forward/backward, save/load |
| `rival` | Obs builder, action decode, train trigger |

### Simulation rules
- Fixed dt (1/60)
- Render interpolates if needed (optional)
- Deterministic RNG seed optional for replays later

### Data flow (one tick)
```
input → player intent
rival: obs → MLP → intent
resolve movement → attacks → hits → HP / meter / KO check
spawn VFX events
```

---

## 10. Milestones

### M0 — Skeleton (boot) ✅
- CMake + raylib link *(Make + vendored raylib shipped; CMakeLists present)*
- Window, clear, fullscreen toggle *(window + ESC; fullscreen later)*
- Fixed timestep empty loop
- Log “Mirror Duel M0”

**Exit:** runs on your machine. **Done.**

### M1 — Arena & bodies ✅
- Obsidian Rift placeholder stage (geo + colors)
- Two capsules, move + dash
- Camera angled; edge collision / ring-out stub
- Ember vs mercury materials (simple)

**Exit:** two characters move in a pretty-ish pit; falling off works. **Done.**

### M2 — Combat juice (one weapon) ✅
- Ember Blades only: light / heavy / block
- Hitboxes, hitstop, sparks, camera punch
- HP + round KO
- Best of 5 loop without learning

**Exit:** fighting already feels fun vs a dumb dummy (scripted or idle). **Done.**

### M3 — Weapons pack ✅
- Add Glaive, Bow, Shield
- Weapon select screen
- Finisher meters + 4 finishers
- Tune so each weapon asks different questions

**Exit:** you can rematch with different kits and it changes the fight. **Done.**

### M4 — Rival brain ✅
- MLP forward in C
- Record player actions; imitate between rounds
- Persistent save/load
- Awakening art stages 0–3
- Shatter Rival

**Exit:** after several rounds, rival clearly copies habits; no training UI. **Done.**
- Run `make test` for MLP + obs unit tests
- Weights: `saves/rival.mdweights`
- Shatter: Delete/Backspace on weapon select

### M5 — Presentation polish ✅
- Stare-down, KO slow-mo, ring-out cinematic
- Between-round reform
- SFX bed + hit sounds
- Menu / profile light polish

**Exit:** mute-test trailer moment exists in-engine. **Done.**
- Skip stare/reform: attack / confirm
- Mute: **M**
- Procedural audio (no asset pack required)

### M6 — Stretch ✅
- Frozen snapshot rematch ("Rematch Past Self" — **F** / pad X)
- Asymmetric weapons mode (**T** / LB on select)
- Controller mapping UI (**C** / Start)
- Particle / juice upgrades (drifts, rim suck, dash afterimages, vignette)
- Balance pass (modest attack-def tuning)

**Exit:** stretch features playable end-to-end. **Done.**
- Snapshot: `saves/rival_snapshot.mdweights`; learning off while frozen
- Binds: `saves/controls.cfg`

### M7 — Rift Hub & co-evolution ✅
- Boot splash → branded Rift Hub over live arena (twins + DUEL CTA)
- Dual progression: Ember Legend (SPARK→INFERNO) ↔ Mercury Awakening
- Soft pause (Resume · Hub · Quit); Match Over → Hub
- Chronicle line + whispers; profile at `saves/profile.md`

**Exit:** hub mute-test + co-evolution readable. **Done.**
- Hub: DUEL · Past Self · Controls · Shatter · Quit
- Esc mid-fight → pause; Esc on Hub → quit
- Shatter resets mirror only; Legend persists
- Design notes (gates, look rules) retained above in §4 progression fantasy

---

## 11. Fun checklist (playtest every milestone)

- [ ] Would I do one more round?
- [ ] Did a hit feel good in my hands?
- [ ] Can I tell weapons apart without reading text?
- [ ] Does the rival ever do something that made me say “rude”?
- [ ] Mute test: does a clash still look cool?
- [ ] Hub test: do I feel *us* getting sharper after a few matches? (M7)

---

## 12. Risks & mitigations

| Risk | Mitigation |
|------|------------|
| Bow projectiles make learning noisy | Delay bow until M3; rich obs; or start bow hitscan |
| MLP too weak / too strong | Tiny net + awakening caps; imitation only at first |
| Scope explosion on VFX | Placeholder meshes + strong timing juice before art |
| Combat not fun | Lock M2 until juice is good; no M3/M4 early |
| C NN bugs | Unit-test forward/backward on XOR / tiny imitation set |
| Hub feels like a pause menu | Full-bleed rift + twin silhouettes; brand first; one CTA |
| Legend gates feel grindy | Low thresholds; wins matter more than time; art > numbers |

---

## 13. Immediate next actions

1. Follow post-M7 roadmap: [ROADMAP.md](ROADMAP.md) (P8 Foundation Polish → … → P13 Release)
2. Brainstorm remains in [IDEAS.md](IDEAS.md)
3. Next build sprint when ready: **P8** (results card, settings, practice)

---

## 14. Change log

| Date | Change |
|------|--------|
| 2026-07-19 | Initial plan: Obsidian Rift, 4 weapons, M0–M6, raylib + C MLP |
| 2026-07-19 | **M3 landed:** 4 weapons, select screen, finishers/meter, projectiles, clearer HUD controls. Next: **M4 rival brain**. |
| 2026-07-19 | **M4 landed:** hand-rolled C MLP, imitation between rounds, `saves/rival.mdweights`, awakening plating, Shatter Rival. `make test` covers MLP + obs. |
| 2026-07-19 | **M5 landed:** stare-down, KO slow-mo, ring-out fall, mirror reform, procedural SFX/bed, UI polish. Mute **M**. Next: **M6 stretch**. |
| 2026-07-20 | **M6 landed:** Rematch Past Self, asymmetric kits, remappable controls, arena juice, balance pass. Plan milestones M0–M6 complete. |
| 2026-07-20 | **M7 planned:** Rift Hub + dual progression (Ember Legend ↔ Mercury Awakening). Look-first hub; single silent profile; pause→hub. |
| 2026-07-20 | **M7 landed:** trailer hub, Ember Legend plating, pause/Hub loop, `saves/profile.md`. Milestones M0–M7 complete. |
| 2026-07-20 | **Post-M7 roadmap:** P8–P13 in ROADMAP.md (polish → arenas → facets/Remembers → trials → deep rift → release). |
| 2026-07-19 | **M2 core wiring:** match-over scene, hitstop-aware fixed update, R rematch/round reset flow, README controls, Makefile `combat.c`/`vfx.c`. Combat/VFX modules still landing. |
