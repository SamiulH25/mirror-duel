#!/usr/bin/env python3
"""Compose Mirror Duel scene music as MIDI (stdlib only).

Each track is a distinct arrangement — different tempo, key, motif, and GM instruments.
Render with scripts/compose_music.sh (FluidSynth + ffmpeg → OGG).
"""
from __future__ import annotations

import argparse
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MIDI_DIR = ROOT / "assets" / "music" / "src"
OGG_DIR = ROOT / "assets" / "music"

# GM program numbers
PROG = {
    "pad": 89,  # warm pad
    "strings": 48,
    "choir": 52,
    "piano": 0,
    "epiano": 4,
    "bell": 14,  # tubular bells / vibraphone-ish via 11
    "vibes": 11,
    "synth_lead": 81,
    "square": 80,
    "bass": 33,  # fingered electric bass
    "bass_synth": 38,
    "cello": 42,
    "brass": 61,
    "horn": 60,
    "kalimba": 108,
    "fx": 96,  # FX rain / atmosphere via 99
    "atmosphere": 99,
    "drums": 0,  # channel 9
}


def vlq(value: int) -> bytes:
    value &= 0x0FFFFFFF
    buf = [value & 0x7F]
    value >>= 7
    while value:
        buf.append(0x80 | (value & 0x7F))
        value >>= 7
    return bytes(reversed(buf))


class Track:
    def __init__(self, channel: int = 0):
        self.channel = channel
        self.events: list[tuple[int, bytes]] = []  # abs tick, data
        self.tick = 0

    def wait(self, delta: int) -> None:
        self.tick += max(0, delta)

    def add(self, data: bytes) -> None:
        self.events.append((self.tick, data))

    def program(self, prog: int) -> None:
        self.add(bytes([0xC0 | (self.channel & 0x0F), prog & 0x7F]))

    def note_on(self, note: int, vel: int = 80) -> None:
        self.add(bytes([0x90 | (self.channel & 0x0F), note & 0x7F, vel & 0x7F]))

    def note_off(self, note: int, vel: int = 0) -> None:
        self.add(bytes([0x80 | (self.channel & 0x0F), note & 0x7F, vel & 0x7F]))

    def note(self, note: int, dur: int, vel: int = 80, gap: int = 0) -> None:
        self.note_on(note, vel)
        self.wait(dur)
        self.note_off(note)
        self.wait(gap)

    def chord(self, notes: list[int], dur: int, vel: int = 70) -> None:
        for n in notes:
            self.note_on(n, vel)
        self.wait(dur)
        for n in notes:
            self.note_off(n)

    def cc(self, ctrl: int, val: int) -> None:
        self.add(bytes([0xB0 | (self.channel & 0x0F), ctrl & 0x7F, val & 0x7F]))

    def end(self) -> None:
        self.add(bytes([0xFF, 0x2F, 0x00]))

    def encode(self) -> bytes:
        self.events.sort(key=lambda e: e[0])
        out = bytearray()
        prev = 0
        for abs_t, data in self.events:
            delta = abs_t - prev
            prev = abs_t
            out += vlq(delta)
            out += data
        return bytes(out)


def write_midi(path: Path, tracks: list[Track], tempo_bpm: int, tpq: int = 480) -> None:
    # Tempo meta on track 0
    tempo = Track(0)
    us_per_beat = int(60_000_000 / tempo_bpm)
    tempo.add(bytes([0xFF, 0x51, 0x03, (us_per_beat >> 16) & 0xFF, (us_per_beat >> 8) & 0xFF, us_per_beat & 0xFF]))
    # Time signature 4/4
    tempo.add(bytes([0xFF, 0x58, 0x04, 0x04, 0x02, 0x18, 0x08]))
    tempo.end()

    all_tracks = [tempo] + tracks
    chunks = []
    for tr in all_tracks:
        data = tr.encode()
        chunks.append(b"MTrk" + struct.pack(">I", len(data)) + data)

    header = b"MThd" + struct.pack(">IHHH", 6, 1, len(all_tracks), tpq)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(header + b"".join(chunks))
    print(f"  wrote {path.relative_to(ROOT)}")


def q(n: int = 1, tpq: int = 480) -> int:
    """n quarter notes in ticks."""
    return tpq * n


def e(n: int = 1, tpq: int = 480) -> int:
    return tpq * n // 2


def s(n: int = 1, tpq: int = 480) -> int:
    return tpq * n // 4


# --- Compositions -----------------------------------------------------------

def compose_boot() -> None:
    """Ceremonial swell — short, rising fifths."""
    pad = Track(0)
    pad.program(PROG["choir"])
    pad.cc(7, 90)
    lead = Track(1)
    lead.program(PROG["bell"])
    lead.cc(7, 70)
    bass = Track(2)
    bass.program(PROG["cello"])
    bass.cc(7, 80)

    # D minor-ish: D F A C
    for bar in range(8):
        root = 50 if bar < 4 else 53
        pad.chord([root, root + 3, root + 7, root + 10], q(4), 55 + bar * 2)
        if bar % 2 == 0:
            lead.note(root + 24, q(2), 60)
            lead.note(root + 31, q(2), 65)
        else:
            lead.wait(q(4))
        bass.note(root - 12, q(4), 70)

    for t in (pad, lead, bass):
        t.end()
    write_midi(MIDI_DIR / "boot.mid", [pad, lead, bass], 72)


def compose_hub() -> None:
    """Cool mercury room — slow A minor pad + kalimba motif."""
    pad = Track(0)
    pad.program(PROG["atmosphere"])
    pad.cc(7, 75)
    motif = Track(1)
    motif.program(PROG["kalimba"])
    motif.cc(7, 55)
    bass = Track(2)
    bass.program(PROG["bass"])
    bass.cc(7, 60)

    # A minor: A C E G
    roots = [45, 45, 48, 43, 45, 41, 43, 45]  # A A C G A F G A
    motif_notes = [69, 72, 76, 72, 71, 69, 67, 69]
    for bar, root in enumerate(roots * 3):  # 24 bars
        pad.chord([root, root + 3, root + 7], q(4), 50)
        bass.note(root - 12, q(4), 55)
        m = motif_notes[bar % len(motif_notes)]
        if bar % 2 == 0:
            motif.note(m, e(1), 50)
            motif.note(m + 3, e(1), 45)
            motif.note(m - 2, e(1), 40)
            motif.wait(e(1))
        else:
            motif.wait(q(4))

    for t in (pad, motif, bass):
        t.end()
    write_midi(MIDI_DIR / "hub.mid", [pad, motif, bass], 68)


def compose_armory() -> None:
    """Metallic choosing tension — E phrygian, vibes + synth bass."""
    bass = Track(0)
    bass.program(PROG["bass_synth"])
    bass.cc(7, 75)
    vibes = Track(1)
    vibes.program(PROG["vibes"])
    vibes.cc(7, 65)
    pad = Track(2)
    pad.program(PROG["pad"])
    pad.cc(7, 50)

    # E F G A B C D E — phrygian colors
    ostinato = [40, 41, 43, 40, 41, 45, 43, 41]
    for bar in range(20):
        for n in ostinato:
            bass.note(n, s(1), 70)
        if bar % 2 == 0:
            vibes.note(64 + (bar % 4), q(1), 55)
            vibes.note(67, q(1), 50)
            vibes.note(71, q(2), 60)
        else:
            vibes.wait(q(4))
        if bar % 4 == 0:
            pad.chord([52, 53, 55, 59], q(4), 45)
        else:
            pad.wait(q(4))

    for t in (bass, vibes, pad):
        t.end()
    write_midi(MIDI_DIR / "armory.mid", [bass, vibes, pad], 96)


def compose_trials() -> None:
    """Formal seal pulse — C minor march, brass + drums."""
    brass = Track(0)
    brass.program(PROG["horn"])
    brass.cc(7, 70)
    drums = Track(9)  # channel 10
    drums.cc(7, 80)
    strings = Track(1)
    strings.program(PROG["strings"])
    strings.cc(7, 55)

    # Kick 36, snare 38, hat 42
    for bar in range(16):
        # March: kick on 1+3, snare 2+4
        for beat in range(4):
            if beat % 2 == 0:
                drums.note(36, e(1), 90)
            else:
                drums.note(38, e(1), 75)
            drums.note_on(42, 50)
            drums.wait(s(1))
            drums.note_off(42)
            drums.wait(s(1))
        root = 48 if bar % 4 < 2 else 46  # C / Bb
        brass.chord([root, root + 3, root + 7], q(2), 65)
        brass.chord([root + 2, root + 5, root + 9], q(2), 60)
        strings.chord([root + 12, root + 15, root + 19], q(4), 40)

    for t in (brass, drums, strings):
        t.end()
    write_midi(MIDI_DIR / "trials.mid", [brass, drums, strings], 88)


def compose_rift_lobby() -> None:
    """Unsettled invitation — F# minor, dissonant intervals."""
    pad = Track(0)
    pad.program(PROG["fx"])
    pad.cc(7, 70)
    lead = Track(1)
    lead.program(PROG["synth_lead"])
    lead.cc(7, 55)
    bass = Track(2)
    bass.program(PROG["bass_synth"])
    bass.cc(7, 65)

    for bar in range(20):
        root = 42 + (0 if bar % 8 < 4 else 2)  # F# / G#
        pad.chord([root, root + 1, root + 6, root + 11], q(4), 48)  # cluster
        bass.note(root - 12, q(2), 70)
        bass.note(root - 5, q(2), 60)
        if bar % 3 == 0:
            for n in (root + 12, root + 15, root + 18, root + 15):
                lead.note(n, e(1), 50)
        else:
            lead.wait(q(4))

    for t in (pad, lead, bass):
        t.end()
    write_midi(MIDI_DIR / "rift_lobby.mid", [pad, lead, bass], 78)


def compose_rift_draft() -> None:
    """Curious / dangerous — arpeggios in Bb minor, epiano."""
    epi = Track(0)
    epi.program(PROG["epiano"])
    epi.cc(7, 70)
    pad = Track(1)
    pad.program(PROG["pad"])
    pad.cc(7, 45)
    bass = Track(2)
    bass.program(PROG["bass"])
    bass.cc(7, 55)

    # Bb minor arps
    arps = [
        [58, 61, 65, 70],  # Bb
        [56, 60, 63, 68],  # Ab
        [53, 56, 60, 65],  # F
        [51, 55, 58, 63],  # Eb
    ]
    for bar in range(16):
        arp = arps[bar % 4]
        pad.chord(arp[:3], q(4), 40)
        bass.note(arp[0] - 12, q(4), 60)
        for n in arp + list(reversed(arp[1:-1])):
            epi.note(n, s(1), 55)

    for t in (epi, pad, bass):
        t.end()
    write_midi(MIDI_DIR / "rift_draft.mid", [epi, pad, bass], 102)


def compose_fight() -> None:
    """Core duel — D minor ostinato, driving."""
    bass = Track(0)
    bass.program(PROG["bass_synth"])
    bass.cc(7, 85)
    lead = Track(1)
    lead.program(PROG["square"])
    lead.cc(7, 50)
    pad = Track(2)
    pad.program(PROG["strings"])
    pad.cc(7, 45)
    drums = Track(9)
    drums.cc(7, 70)

    pattern = [38, 38, 41, 38, 36, 38, 43, 41]  # D ostinato
    for bar in range(24):
        for n in pattern:
            bass.note(n, s(1), 80)
        # Light hats
        for _ in range(8):
            drums.note(42, s(1), 40)
        if bar % 4 == 0:
            pad.chord([50, 53, 57], q(4), 40)
            lead.note(62, q(1), 55)
            lead.note(65, q(1), 50)
            lead.note(69, q(2), 60)
        elif bar % 4 == 2:
            pad.chord([48, 51, 55], q(4), 40)
            lead.wait(q(4))
        else:
            pad.wait(q(4))
            lead.wait(q(4))

    for t in (bass, lead, pad, drums):
        t.end()
    write_midi(MIDI_DIR / "fight.mid", [bass, lead, pad, drums], 118)


def compose_fight_facet() -> None:
    """Memory echo of fight — slower, choir + delayed motif in C# minor."""
    choir = Track(0)
    choir.program(PROG["choir"])
    choir.cc(7, 65)
    lead = Track(1)
    lead.program(PROG["piano"])
    lead.cc(7, 55)
    bass = Track(2)
    bass.program(PROG["cello"])
    bass.cc(7, 60)

    motif = [61, 64, 68, 64, 63, 61, 59, 61]  # C# motif
    for bar in range(20):
        root = 49 if bar % 4 < 2 else 47
        choir.chord([root, root + 3, root + 7, root + 10], q(4), 50)
        bass.note(root - 12, q(4), 55)
        if bar % 2 == 1:
            for n in motif:
                lead.note(n, s(1), 45)
        else:
            lead.wait(q(4))

    for t in (choir, lead, bass):
        t.end()
    write_midi(MIDI_DIR / "fight_facet.mid", [choir, lead, bass], 92)


def compose_fight_practice() -> None:
    """Lighter stakes — major-tinged G, soft drums."""
    bass = Track(0)
    bass.program(PROG["bass"])
    bass.cc(7, 60)
    lead = Track(1)
    lead.program(PROG["epiano"])
    lead.cc(7, 55)
    drums = Track(9)
    drums.cc(7, 45)

    for bar in range(16):
        root = 43 if bar % 4 != 3 else 45  # G / A
        for beat in range(4):
            bass.note(root - 12 if beat == 0 else root - 5, e(1), 55)
            drums.note(42, e(1), 35)
        lead.note(root + 12, q(1), 50)
        lead.note(root + 16, q(1), 45)
        lead.note(root + 19, q(2), 50)

    for t in (bass, lead, drums):
        t.end()
    write_midi(MIDI_DIR / "fight_practice.mid", [bass, lead, drums], 100)


def compose_fight_past() -> None:
    """Frozen mirror — icy high pad, sparse low hits, B minor."""
    pad = Track(0)
    pad.program(PROG["atmosphere"])
    pad.cc(7, 70)
    ice = Track(1)
    ice.program(PROG["bell"])
    ice.cc(7, 45)
    bass = Track(2)
    bass.program(PROG["bass_synth"])
    bass.cc(7, 50)

    for bar in range(18):
        root = 47  # B
        pad.chord([root + 12, root + 15, root + 19, root + 24], q(4), 40)
        if bar % 4 == 0:
            bass.note(root - 12, q(4), 60)
        else:
            bass.wait(q(4))
        if bar % 3 == 0:
            ice.note(root + 24, q(2), 40)
            ice.note(root + 31, q(2), 35)
        else:
            ice.wait(q(4))

    for t in (pad, ice, bass):
        t.end()
    write_midi(MIDI_DIR / "fight_past.mid", [pad, ice, bass], 70)


def compose_rift_fight() -> None:
    """Urgent stacked pressure — odd accent, faster, C minor."""
    bass = Track(0)
    bass.program(PROG["bass_synth"])
    bass.cc(7, 90)
    lead = Track(1)
    lead.program(PROG["synth_lead"])
    lead.cc(7, 55)
    drums = Track(9)
    drums.cc(7, 75)
    brass = Track(2)
    brass.program(PROG["brass"])
    brass.cc(7, 40)

    # 7/8-ish feel via groupings 3+2+2 in 4/4 ticks (syncopation)
    for bar in range(24):
        accents = [36, 0, 0, 38, 0, 36, 0, 38]
        for i, hit in enumerate(accents):
            if hit:
                drums.note(hit, s(1), 85 if hit == 36 else 70)
            else:
                drums.note(42, s(1), 35)
        for n in (36, 36, 39, 36, 34, 36, 41, 39):
            bass.note(n, s(1), 85)
        if bar % 4 == 0:
            brass.chord([48, 51, 55], q(2), 50)
            brass.wait(q(2))
            lead.note(60, e(1), 60)
            lead.note(63, e(1), 55)
            lead.note(67, e(1), 65)
            lead.note(65, e(1), 55)
        else:
            brass.wait(q(4))
            lead.wait(q(4))

    for t in (bass, lead, drums, brass):
        t.end()
    write_midi(MIDI_DIR / "rift_fight.mid", [bass, lead, drums, brass], 132)


def compose_results() -> None:
    """Aftermath — descending resolve, neither fight nor hub."""
    piano = Track(0)
    piano.program(PROG["piano"])
    piano.cc(7, 70)
    strings = Track(1)
    strings.program(PROG["strings"])
    strings.cc(7, 50)
    bass = Track(2)
    bass.program(PROG["cello"])
    bass.cc(7, 55)

    # Descending A minor
    chords = [
        [57, 60, 64],  # A
        [55, 58, 62],  # G
        [53, 57, 60],  # F
        [52, 55, 59],  # E
    ]
    for cycle in range(4):
        for ch in chords:
            strings.chord(ch, q(4), 45)
            bass.note(ch[0] - 24, q(4), 55)
            piano.note(ch[0], q(1), 55)
            piano.note(ch[1], q(1), 50)
            piano.note(ch[2], q(2), 60)

    for t in (piano, strings, bass):
        t.end()
    write_midi(MIDI_DIR / "results.mid", [piano, strings, bass], 64)


def compose_pause() -> None:
    """Soft hold — very quiet drone + rare chime."""
    pad = Track(0)
    pad.program(PROG["pad"])
    pad.cc(7, 55)
    chime = Track(1)
    chime.program(PROG["vibes"])
    chime.cc(7, 35)

    for bar in range(12):
        pad.chord([45, 52, 57], q(4), 35)
        if bar % 4 == 3:
            chime.note(69, q(2), 30)
            chime.wait(q(2))
        else:
            chime.wait(q(4))

    for t in (pad, chime):
        t.end()
    write_midi(MIDI_DIR / "pause.mid", [pad, chime], 56)


COMPOSERS = {
    "boot": compose_boot,
    "hub": compose_hub,
    "armory": compose_armory,
    "trials": compose_trials,
    "rift_lobby": compose_rift_lobby,
    "rift_draft": compose_rift_draft,
    "fight": compose_fight,
    "fight_facet": compose_fight_facet,
    "fight_practice": compose_fight_practice,
    "fight_past": compose_fight_past,
    "rift_fight": compose_rift_fight,
    "results": compose_results,
    "pause": compose_pause,
}


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("tracks", nargs="*", help="Track names (default: all)")
    args = ap.parse_args()
    names = args.tracks or list(COMPOSERS.keys())
    MIDI_DIR.mkdir(parents=True, exist_ok=True)
    print("Composing MIDI:")
    for name in names:
        if name not in COMPOSERS:
            raise SystemExit(f"Unknown track: {name}")
        COMPOSERS[name]()


if __name__ == "__main__":
    main()
