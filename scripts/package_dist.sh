#!/usr/bin/env bash
# Refresh dist/linux and zip both platforms with correct names.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

pack_zip() {
  local zipname="$1"
  shift
  if command -v zip >/dev/null 2>&1; then
    zip -qr "$zipname" "$@"
    return
  fi
  python3 - "$zipname" "$@" <<'PY'
import sys, zipfile
from pathlib import Path
zpath = Path(sys.argv[1])
with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as zf:
    for name in sys.argv[2:]:
        p = Path(name)
        if p.is_dir():
            for f in sorted(p.rglob("*")):
                if f.is_file():
                    zf.write(f, f.as_posix())
        elif p.is_file():
            zf.write(p, p.as_posix())
print("wrote", zpath)
PY
}

echo "==> Linux binary"
make -j"$(nproc)"
mkdir -p dist/linux/assets
cp -f mirror_duel dist/linux/
strip dist/linux/mirror_duel || true
cp -f assets/icon.png dist/linux/assets/
cp -f assets/icon.ico dist/linux/assets/ 2>/dev/null || true
cat > dist/linux/mirror-duel.desktop <<'DESK'
[Desktop Entry]
Type=Application
Name=Mirror Duel
Comment=1v1 arena fighter vs a hand-rolled neural rival
Exec=./mirror_duel
Icon=./assets/icon.png
Terminal=false
Categories=Game;ActionGame;
DESK
cp -f README.md dist/linux/ 2>/dev/null || true
cat > dist/linux/README.txt <<'TXT'
Mirror Duel — Linux
Run ./mirror_duel from this folder (keeps assets/ beside the binary).
Esc is scene back, not quit. Quit from the Rift Hub.
TXT

rm -f dist/linux/Mirror\ Dual.zip dist/linux/Mirror\ Duel.zip
(
  cd dist/linux
  files=(mirror_duel assets mirror-duel.desktop README.txt)
  [[ -f README.md ]] && files+=(README.md)
  pack_zip "Mirror Duel.zip" "${files[@]}"
)

if [[ -f dist/windows/MirrorDuel.exe ]]; then
  mkdir -p dist/windows/assets
  cp -f assets/icon.png dist/windows/assets/
  cp -f assets/icon.ico dist/windows/assets/ 2>/dev/null || true
  rm -f dist/windows/Mirror\ Dual.zip dist/windows/Mirror\ Duel.zip
  (
    cd dist/windows
    files=(MirrorDuel.exe assets)
    shopt -s nullglob
    for f in *.dll README.md README.txt; do
      [[ -e "$f" ]] && files+=("$f")
    done
    pack_zip "Mirror Duel.zip" "${files[@]}"
  )
fi

echo "Packaged:"
ls -lh dist/linux/Mirror\ Duel.zip 2>/dev/null || true
ls -lh dist/windows/Mirror\ Duel.zip 2>/dev/null || true
