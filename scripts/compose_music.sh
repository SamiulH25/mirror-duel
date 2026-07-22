#!/usr/bin/env bash
# Compose MIDI → render with FluidSynth → OGG Vorbis for Mirror Duel.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

SF_DIR="$ROOT/third_party/soundfonts"
SF2="$SF_DIR/FluidR3_GM.sf2"
# Smaller fallback if FluidR3 unavailable
SF2_ALT="$SF_DIR/TimGM6mb.sf2"
MIDI_DIR="$ROOT/assets/music/src"
OGG_DIR="$ROOT/assets/music"
WAV_DIR="$ROOT/assets/music/tmp_wav"

mkdir -p "$SF_DIR" "$OGG_DIR" "$WAV_DIR"

fetch_sf2() {
  if [[ -f "$SF2" ]]; then
    echo "Soundfont: $SF2"
    return
  fi
  if [[ -f "$SF2_ALT" ]]; then
    SF2="$SF2_ALT"
    echo "Soundfont: $SF2"
    return
  fi
  echo "==> Fetching TimGM6mb.sf2 (compact GM soundfont)"
  # MuseScore SVN raw export (GPL TimGM6mb)
  curl -fL --max-time 180 -o "$SF2_ALT" \
    "https://sourceforge.net/p/mscore/code/HEAD/tree/trunk/mscore/share/sound/TimGM6mb.sf2?format=raw"
  SF2="$SF2_ALT"
  echo "Soundfont: $SF2"
}

need() {
  command -v "$1" >/dev/null 2>&1 || {
    echo "Missing tool: $1" >&2
    exit 1
  }
}

need python3
need fluidsynth
need ffmpeg

echo "==> Compose MIDI"
python3 "$ROOT/scripts/compose_music.py"

fetch_sf2

echo "==> Render + encode OGG"
shopt -s nullglob
for mid in "$MIDI_DIR"/*.mid; do
  base="$(basename "$mid" .mid)"
  wav="$WAV_DIR/${base}.wav"
  ogg="$OGG_DIR/${base}.ogg"
  echo "  $base"
  # -g: gain; -F: file output; -r sample rate; -ni: no shell, no MIDI in
  # -F must precede soundfont/MIDI positional args; -a file avoids ALSA/JACK noise
  fluidsynth -ni -a file -g 0.6 -r 44100 -F "$wav" "$SF2" "$mid" >/dev/null
  # Mono 22.05 kHz keeps playlist ~2–4 MB for AppImage
  ffmpeg -y -hide_banner -loglevel error -i "$wav" -ac 1 -ar 22050 -c:a libvorbis -q:a 2 "$ogg"
  rm -f "$wav"
  ls -lh "$ogg" | awk '{print "    "$5"  "$9}'
done
rmdir "$WAV_DIR" 2>/dev/null || rm -rf "$WAV_DIR"

echo "Done. Tracks in $OGG_DIR"
