# Rift Frames — Phase Checklist (RF0–RF8)

> Descent-first rebrand tracker. Plan source (do not edit from agents casually): Cursor plan `descent_first_rebrand`.
>
> World: [LORE_WORLD.md](LORE_WORLD.md) **Redline Sector**. Design spine: [RIFT_FRAMES.md](RIFT_FRAMES.md).
> **Title lock (RF8):** **Mirror Duel: Redline Sector**.
> Kiln / forge pack: [LORE_KILN.md](LORE_KILN.md) (**superseded**).

**Stream owners (every phase):**

| Stream | Owns | Must not |
|--------|------|----------|
| **S1 Combat** | `src/fight/`, `src/weapons/`, Hard-Swap | Rival training math |
| **S2 Imprint** | `src/rival/`, run-brain, fidelity | Hub layout / copy tone |
| **S3 Run/Meta** | `src/riftrun/`, save paths, drafts, ghosts | Per-frame VFX polish |
| **S4 Shell/UI** | `src/render/*ui*`, menu/boot, whispers | MLP weights |
| **S5 Present** | VFX, camera, music IDs, plating | Save schema |

Merge order when conflicts: **S3 → S1 → S2 → S4 → S5**.

---

## RF0 — Spec freeze and scaffolding

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S3 · S4 · S5 |
| **Exit** | Cold boot → Bay 7 brief; primary nav = Descent + Settings/Controls/Credits (+ Quit); this index exists; music feeling map documented; `make CC=gcc` OK |

- [x] S4: Bay 7 brief shell; hide Duel / Past Self / Facets / Fusion / Trials / Practice / Chronicle / Shatter from primary nav
- [x] S3: Rift Run API inventory + `MdFrameLoadout` schema sketch (docs only)
- [x] S5: Music playlist feeling map (file IDs unchanged)
- [x] Docs: this checklist + session log in [RIFT_FRAMES.md](RIFT_FRAMES.md)

---

## RF1 — Vertical slice (ugly but complete)

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S1 · S2 · S3 · S4 · S5 |
| **Exit** | Clear a short Descent (4 nodes); finale uses player arms; ≥1 mid-run pattern-match whisper; playable though ugly; `make CC=gcc` OK |

- [x] S1: Dual-arm data model + Hard-Swap stub (`Q` / pad Y; open window + meter cost + CD)
- [x] S3: Short node graph (4) + one hangar Field Strip (Frame/Arm) + Prime copies player active arm
- [x] S2: Fidelity stub by node index (learn_mul / trust damp → raise → Prime max)
- [x] S4: Bay 7 + Field Strip UI + Redline whispers / callsigns (`R-7/RIM` style)
- [x] S5: Minimal cold-copy tint on Descent rival

**RF1 play path:** Bay 7 → Descent → armory pick → Contact → Field Strip → Contact → Continue → Draft Tease → Continue → Prime Draft → Bay 7 after-action.

**Tester notes (manual):** Hard-Swap mid-fight; hangar Frame vs Arm; whisper “Pattern match on your line.” by node 2; Prime kit matches your active hardpoint; rival reads colder/polymer; Abort Sortie returns to Bay 7.
---

## RF2 — Frame loadout and Hard-Swap depth

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S1 · S2 · S4 · S5 |
| **Exit** | Dual-arm play feels intentional; swap is a commitment clones can later punish; `make CC=gcc` OK |

- [x] S1: Full Hard-Swap rules (0.55s open, 1.4× vuln, Q/Y cancel, meter cost, CD); active-arm aim/fire; Split Load default
- [x] S1/Weapons: Split pairs Blades↔Shield, Bow↔Glaive; Descent dmg damp on Bow/Glaive
- [x] S4: Laminated-spec loadout HUD + open/cool/ready Hard-Swap telegraphs
- [x] S2: Hard-Swap button + open-frame obs features logged into demos (panic weight)
- [x] S5: Field-strip / open-frame VFX (military stencil + plating gap)

**Hard-Swap rules (RF2):** Press `Q` / pad Y → frame opens 0.55s (crawl, no fire/block/dash, +40% damage taken). Commit on timer → flip L/R hardpoint, −22 meter, 1.6s cool. Press again while open → cancel (0.5s cool, no flip). Aim/fire always map to active hardpoint.

**Split Load defaults:** armory pick → LEFT; complementary RIGHT (Blades/Shield or Bow/Glaive).

---

## RF3 — Hangar economy (run upgrades)

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S1 · S2 · S3 · S4 |
| **Exit** | Full-length Descent (~9 nodes); meaningful build identity; loss drops run-scoped gear; `make CC=gcc` OK |

- [x] S3: Frame / Hardpoints / Systems / Blacksite slots; persist loadout on active save (`systems` + hardpoints + frame)
- [x] S4: Field-Strip / Bay draft screens (Corps stamp language); no shop meta
- [x] S1: Apply Frame stats (move/HP/dash) + Systems into fight init
- [x] S2: Silence / Echo Flood mods speak imprint bleed (not ML)
- [x] Restore `MD_RIFTRUN_NODES=9`; draft after every clear 1–8

**RF3 play path:** Bay 7 → armory → Contact → Field Strip (odd clears) / Bay Blacksite (even) ×4 cycles → nodes 7–8 Converge/Draft Tease → Prime Draft → after-action. Loss / Abort clears `saves/riftrun/active.md` (run gear dropped).

**Upgrade flow (node → node):**
| Cleared | Next screen | Slot mix |
|---------|-------------|----------|
| 1, 3, 5, 7 | **Field Strip** | Frame · Hardpoint · Systems (3-offer) |
| 2, 4, 6, 8 | **Bay Draft** | Blacksite LAW / KIT / IMPRINT (3-offer; imprint pressure on 5 & 8) |
| 9 (Prime win) | After-action | Run ends; gear not kept |

**Systems (Corps issue bitflags):** Boost Coil · Heat Sink · Reform Pack · Radar Sweep (legacy boons migrate here on pick/load).
---

## RF4 — Clone fidelity ramp (Acts I–III)

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S2 · S3 · S4 · S5 |
| **Exit** | Blind playtester: “they fight like me” before finale; still reads as Corps contacts until late; `make CC=gcc` OK |

- [x] S2: Fidelity ladder by node band (Act I damp + wrong kits; Act II habit rhyme; Act III converge); run-brain isolation tuned
- [x] S3: Contact naming tables; kit random early → converge late; ghost title = sortie name
- [x] S4: Pattern match / Imprint bleed / Callsign match · Disregard; radio-static whisper HUD
- [x] S5: Cold-copy readability ramp (polymer sheen + late paint drift); no clone spoilers (RF5)

**Act → node bands (9-node Descent):**

| Act | Nodes | Feel |
|-----|-------|------|
| **I** | 1–3 | Sortie Contacts — damp learn, randomized wrong kits, distinct Corps callsigns |
| **II** | 4–6 | Habit rhyme — imprint trust up, off-hand/counter kits, Pattern match / Imprint bleed |
| **III** | 7–8 | Callsign + silhouette converge (`BRD-7`→`B-07` + paint drift) |
| Prime | 9 | Max fidelity (reveal polish = RF5) |

**Whispers:** n1 contact stamp · n4 Pattern match · n5 Imprint bleed · n7 Callsign match. Disregard · n9 Prime inbound.
---

## RF5 — Prime Draft finale and reveal

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S1 · S2 · S3 · S4 · S5 |
| **Exit** | Clearing Descent feels like beating yourself; ghost on Bay 7 wall; `make CC=gcc` OK |

- [x] S3/S1: Finale = player run build (frame / hardpoints / systems / Blacksite stamps); equal weight (Dropped Kit deferred)
- [x] S2: Max fidelity; equal Frame HP/move/dash + Systems meter/dash on both; bow/glaive damp both sides
- [x] S4: Whisper set + first-clear reveal line (*They were not contacts. They were drafts.*)
- [x] S5: Briefing-room finale lighting; dogtag flash tell (`B-07` / DOGTAG MATCH)
- [x] S3: After-action echo filing (loadout on ghost record); clears counter; boons Descent-tied

**Prime equal weight:** Node 9 copies Split Load L/R + active arm, Frame class, Systems (Heat Sink meter + Boost dash on both), Blacksite fight stamps. Rival Hard-Swap enabled. No rival HP/dmg inflation.

**Whisper arc:** n8 pre-boss *Prime Draft inbound* · n9 finale *You taught it. It logged everything.* · first clear reveal · later *Frame recovered* / *After-action echo filed — [sortie]*.

**Ghost filing:** `saves/riftrun/ghosts/` stores frame / hardpoints / systems + weights; Face Ghosts rematch restores loadout. Bay 7 dogtag board + cold-copy wall silhouettes = RF6.
---

## RF6 — Bay 7 shell and meta

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S2 · S3 · S4 · S5 |
| **Exit** | Product reads Redline Sector; Descent is the default verb; `make CC=gcc` OK |

- [x] S4: Dogtag board, after-action terminal, Descent CTA; Imprint Scar invite-only; no Duel/Trials primary
- [x] S3: Meta = scars + after-action ghosts (no cosmetics / power-creep starters)
- [x] S2: Purge Echo Line on Bay 7 — wipe live echo, scars + dogtags remain; Redline copy
- [x] S5: Muddy hangar + floor tape; locked lab door; hot-trace player vs cold-copy twin/ghosts

**Bay 7 nav (RF6):** `DESCENT` (CTA) → `Imprint Scar` (invite only) → `Purge Echo Line` → Settings → Controls → Credits → Quit. `[` / `]` cycle scar invite.

**Purge Echo Line:** Confirm twice — *"Purge live echo. Scars remain."* / Directive 14-C. `md_rival_shatter` clears live + snapshot; facets & `saves/riftrun/ghosts/` persist; bay darkens (`shatter_scar`).
---

## RF7 — World presentation pass

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S1 · S4 · S5 |
| **Exit** | Trailer-silent clip reads military mech range, not pure ember myth; `make CC=gcc` OK |

- [x] S5: Arena/wound skins — surplus hazard tape early → clean-room strip grid deeper (`rr_descent_node`); Frame silhouette (pauldrons / chest / hip / hardpoint mounts)
- [x] S4: Copy sweep — pause **Abort Sortie** / Bay 7; Descent results CONTACT CLOSED · OPERATOR HOLDS · FRAME DOWN; Contact Clock; WEAPONS FREE / FRAME REFORMS / FRAME KO
- [x] S5/Audio: Music feeling labels aligned (file IDs stay); `MD_SFX_RADIO` Corps chirp on node whispers; playlist uniqueness kept
- [x] S1: Hard-Swap open/commit camera shake; Descent KO zoom + shake nudge

**Floor read (staredown pit labels):** nodes 1–3 Surplus Range · 4–6 Clearance Strip · 7–8 Clean-Room Deck · 9 Briefing Chamber.

**Trailer still:** muddy surplus tape early, sterile lab strips late, boxy Frame plating — military range over ember myth alone.
---

## RF8 — Depth, balance, release seal

| | |
|--|--|
| **Status** | Done (2026-07-22) |
| **Streams** | S1 · S2 · S3 · S4 · S5 · Docs |
| **Exit** | Playtest wants another Descent; package ships Redline build; `make CC=gcc` OK |

- [x] S3: Mutation seasonality (`clears%3` ban rotate); ghost rematch as **Echo Copies**; crash-resume atomic tmp+rename + field clamp
- [x] S1/S2: Balance — bow/glaive damp; fidelity fairness (trust cap 0.72, Descent aim snap 0.68, trust bonuses down)
- [x] S4: Onboarding — Hard-Swap tip on first Descent node 1; first dogtag / Echo Copy whisper; volumes + reduce flash remain wired
- [x] S5: Version **1.3.0 / Redline Sector**; AppImage + zips via `package_dist.sh`; README sync
- [x] Docs: Title lock **Mirror Duel: Redline Sector**; open Qs archived; session logs

**RF8 play notes:** Bay drafts rotate banned LAW/KIT by clear season; Continue Descent after crash; Echo Copies rematch from Descent lobby / dogtag wall; first Descent whispers Hard-Swap; Settings still own Reduce flash + volumes.
---

## RF0 / S3 — Rift Run API inventory (brief)

Source of truth: `src/riftrun/riftrun.h` + `MdRiftRunState` in `src/core/types.h`.

| API / surface | Role today |
|---------------|------------|
| `md_riftrun_init` / `load_meta` | Zero run state; load clears / best / boons |
| `md_riftrun_unlocked` | RF0: always true (Descent open on Bay 7) |
| `md_riftrun_begin` | Start run with player weapon; seed nodes |
| `md_riftrun_on_match_over` | Advance node / open draft / clear / end |
| `md_riftrun_generate_offers` / `pick_offer` | 3-mutation draft between nodes |
| `md_riftrun_apply_to_fight` | Push stack + kit rules into fight |
| `md_riftrun_filter_damage` / `tick` | Combat hooks (shared HP, rage, heal bank, …) |
| `md_riftrun_abort_to_hub` | Give up → Bay 7 |
| Ghosts: `ghost_count` / `ghost_at` / `begin_ghost` | After-action echo rematch |
| Save: `save_active` / `continue` / `try_resume` / `clear_active_save` | Crash resume under `saves/riftrun/` |
| Mutations | `MdMutationId` RULE / KIT / RIVAL / BOON kinds; stack + next-only |

**Nodes:** `MD_RIFTRUN_NODES` (**9** — full Descent). **Offers:** `MD_RIFTRUN_OFFER_COUNT` (3).

**RF1–RF5 loadout:** `hardpoint[L/R]`, `active_hardpoint`, `frame`, `systems_mask`, Blacksite `stack[]`, hangar/Bay drafts, `md_riftrun_advance_node` / `MD_MATCH_OVER_RIFT_NEXT`, Hard-Swap fight stamps. **RF5 Prime:** `rr_prime_equal` full build clone + rival Hard-Swap; ghosts file loadout (`loadout` / `frame` / `hp_l` / `hp_r` / `systems`).
---

## RF0 / S3 — `MdFrameLoadout` / run-upgrade schema (landed RF3)

Implemented in `MdRiftRunState` (`src/core/types.h`) + `src/riftrun/`:

```c
/* Live fields (not a separate struct yet — same shape as the sketch). */
MdFrameClass frame;                 /* Light / Mid / Heavy → move / HP / dash */
MdWeaponId hardpoint[MD_HP_COUNT];  /* Split Load default */
int systems_mask;                   /* MD_SYS_BOOST | HEAT_SINK | REFORM | RADAR */
MdMutationId stack[MD_RIFTRUN_STACK_MAX]; /* Blacksite mods */
```

Persist on active save (`saves/riftrun/active.md`): `hp_l` / `hp_r` / `active_hp` / `frame` / `systems` + stack. Losing or aborting a run clears the active save (run-scoped gear dropped). **RF5 Prime Draft** clones the live loadout onto the finale rival (equal weight); ghost index files the same for Bay 7 rematch.
---

## RF0 / S5 — Music playlist feeling map

Enum + OGG **file IDs stay** (`hub.ogg`, `rift_lobby.ogg`, …). Feelings only:

| `MdMusicId` | File | Redline feeling |
|-------------|------|-----------------|
| `MD_MUSIC_BOOT` | `boot.ogg` | Corps seal / cold boot |
| `MD_MUSIC_HUB` | `hub.ogg` | **Bay 7** muddy hangar brief |
| `MD_MUSIC_ARMORY` | `armory.ogg` | Hardpoint issue bay |
| `MD_MUSIC_TRIALS` | `trials.ogg` | Deferred gym |
| `MD_MUSIC_RIFT_LOBBY` | `rift_lobby.ogg` | **Descent brief** / sortie lobby |
| `MD_MUSIC_RIFT_DRAFT` | `rift_draft.ogg` | **Field-Strip** / Bay draft |
| `MD_MUSIC_FIGHT` | `fight.ogg` | Deferred Hub duel |
| `MD_MUSIC_FIGHT_FACET` | `fight_facet.ogg` | Deferred scar invite |
| `MD_MUSIC_FIGHT_PRACTICE` | `fight_practice.ogg` | Deferred practice |
| `MD_MUSIC_FIGHT_PAST` | `fight_past.ogg` | Deferred Dropped Kit |
| `MD_MUSIC_RIFT_FIGHT` | `rift_fight.ogg` | **Descent** floors (surplus→lab) |
| `MD_MUSIC_RESULTS` | `results.ogg` | After-action terminal |
| `MD_MUSIC_PAUSE` | `pause.ogg` | **Abort Sortie** overlay |

Comments mirrored in `src/audio/audio.h` / `audio.c`. RF7 adds procedural `MD_SFX_RADIO` (Corps chirp) — not a playlist track.
