#!/usr/bin/env bash
# Package Mirror Duel release artifacts:
#   Linux  → dist/linux/Mirror_Duel-<ver>-x86_64.AppImage
#   Windows → dist/windows/MirrorDuel.exe (+ DLLs/assets) and Mirror_Duel-<ver>-windows-x86_64.zip
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

VERSION="$(sed -n 's/.*MD_VERSION_STRING *"\([^"]*\)".*/\1/p' src/core/version.h | head -n1)"
CODENAME="$(sed -n 's/.*MD_VERSION_CODENAME *"\([^"]*\)".*/\1/p' src/core/version.h | head -n1)"
[[ -n "$VERSION" ]] || VERSION="0.0.0"
[[ -n "$CODENAME" ]] || CODENAME="dev"
ARCH="$(uname -m)"
TOOLS_DIR="$ROOT/third_party/appimage-tools"
APPIMAGETOOL_URL="https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"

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

fetch_appimagetool() {
  mkdir -p "$TOOLS_DIR"
  local tool="$TOOLS_DIR/appimagetool-x86_64.AppImage"
  if [[ ! -x "$tool" ]]; then
    echo "==> Fetching appimagetool"
    curl -fsSL -o "$tool" "$APPIMAGETOOL_URL"
    chmod +x "$tool"
  fi

  # Prefer extracted binary when FUSE is unavailable (common on some hosts).
  if [[ ! -x "$TOOLS_DIR/squashfs-root/AppRun" ]]; then
    echo "==> Extracting appimagetool (no FUSE required at runtime)"
    (
      cd "$TOOLS_DIR"
      ./appimagetool-x86_64.AppImage --appimage-extract >/dev/null
    )
  fi
}

run_appimagetool() {
  local appdir="$1"
  local outfile="$2"
  fetch_appimagetool
  if [[ -x "$TOOLS_DIR/squashfs-root/AppRun" ]]; then
    ARCH=x86_64 "$TOOLS_DIR/squashfs-root/AppRun" "$appdir" "$outfile"
  else
    ARCH=x86_64 "$TOOLS_DIR/appimagetool-x86_64.AppImage" "$appdir" "$outfile"
  fi
}

package_linux_appimage() {
  echo "==> Linux portable binary (glibc 2.35)"
  ./scripts/build_linux_portable.sh

  local out="$ROOT/dist/linux"
  local appdir="$out/MirrorDuel.AppDir"
  local appimage="$out/Mirror_Duel-${VERSION}-x86_64.AppImage"

  rm -rf "$appdir"
  mkdir -p \
    "$appdir/usr/bin" \
    "$appdir/usr/share/mirror-duel/assets" \
    "$appdir/usr/share/applications" \
    "$appdir/usr/share/icons/hicolor/512x512/apps"

  cp -f mirror_duel "$appdir/usr/bin/"
  strip "$appdir/usr/bin/mirror_duel" || true
  # Ship icons + music playlist (OGG); preserve music/ subdirectory.
  mkdir -p "$appdir/usr/share/mirror-duel/assets/music"
  cp -f assets/icon.png "$appdir/usr/share/mirror-duel/assets/"
  cp -f assets/icon.ico "$appdir/usr/share/mirror-duel/assets/" 2>/dev/null || true
  cp -f assets/music/*.ogg "$appdir/usr/share/mirror-duel/assets/music/" 2>/dev/null || true
  # Also beside the binary for GetApplicationDirectory() lookups.
  mkdir -p "$appdir/usr/bin/assets/music"
  cp -f assets/icon.png "$appdir/usr/bin/assets/"
  cp -f assets/icon.ico "$appdir/usr/bin/assets/" 2>/dev/null || true
  cp -f assets/music/*.ogg "$appdir/usr/bin/assets/music/" 2>/dev/null || true

  cp -f assets/icon.png "$appdir/usr/share/icons/hicolor/512x512/apps/mirror-duel.png"
  cp -f assets/icon.png "$appdir/mirror-duel.png"

  cat > "$appdir/mirror-duel.desktop" <<'DESK'
[Desktop Entry]
Type=Application
Name=Mirror Duel
Comment=1v1 arena fighter vs a hand-rolled neural rival
Exec=mirror_duel
Icon=mirror-duel
Terminal=false
Categories=Game;ActionGame;
DESK
  cp -f "$appdir/mirror-duel.desktop" "$appdir/usr/share/applications/"

  # Writable saves live under XDG data; AppImage root is read-only.
  cat > "$appdir/AppRun" <<'APPRUN'
#!/bin/bash
set -euo pipefail
APPDIR="$(dirname "$(readlink -f "$0")")"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}/mirror-duel"
mkdir -p "$DATA/saves" "$DATA/assets"

SRC_ASSETS="$APPDIR/usr/share/mirror-duel/assets"
if [[ -d "$SRC_ASSETS" ]]; then
  # Recursive copy so assets/music/*.ogg lands under DATA/assets/music/
  while IFS= read -r -d '' f; do
    rel="${f#"$SRC_ASSETS"/}"
    dest="$DATA/assets/$rel"
    mkdir -p "$(dirname "$dest")"
    if [[ ! -e "$dest" ]] || [[ "$f" -nt "$dest" ]]; then
      cp -f "$f" "$dest"
    fi
  done < <(find "$SRC_ASSETS" -type f -print0)
fi

cd "$DATA"
exec "$APPDIR/usr/bin/mirror_duel" "$@"
APPRUN
  chmod +x "$appdir/AppRun"

  cat > "$out/README.txt" <<TXT
Mirror Duel ${VERSION} — Linux (${CODENAME})

Preferred: run the AppImage
  chmod +x Mirror_Duel-${VERSION}-x86_64.AppImage
  ./Mirror_Duel-${VERSION}-x86_64.AppImage

Or run the portable ELF from this folder:
  ./mirror_duel

Built against glibc 2.35 (Ubuntu 22.04 / Fedora 37+).
Needs a working OpenGL driver (Mesa or proprietary).

AppImage saves live in:
  ~/.local/share/mirror-duel/saves/

Loose ./mirror_duel writes ./saves next to the cwd.

Esc is scene back, not quit. Quit from the Rift Hub.
TXT
  cp -f README.md "$out/" 2>/dev/null || true

  echo "==> Building AppImage"
  rm -f "$appimage" "$out/Mirror_Duel-"*-x86_64.AppImage
  # appimagetool needs a version for the update info / naming; set via env.
  export VERSION
  run_appimagetool "$appdir" "$appimage"

  # Keep a stable local copy name for convenience.
  ln -sfn "$(basename "$appimage")" "$out/Mirror_Duel.AppImage"

  # Portable folder + zip for users who don't use AppImage.
  mkdir -p "$out/assets/music"
  cp -f assets/icon.png "$out/assets/"
  cp -f assets/icon.ico "$out/assets/" 2>/dev/null || true
  cp -f assets/music/*.ogg "$out/assets/music/" 2>/dev/null || true
  cp -f mirror_duel "$out/"
  strip "$out/mirror_duel" || true
  cat > "$out/mirror-duel.desktop" <<'DESK'
[Desktop Entry]
Type=Application
Name=Mirror Duel
Comment=1v1 arena fighter vs a hand-rolled neural rival
Exec=./mirror_duel
Icon=./assets/icon.png
Terminal=false
Categories=Game;ActionGame;
DESK

  local zipname="Mirror_Duel-${VERSION}-linux-x86_64.zip"
  rm -f "$out"/Mirror\ Duel.zip "$out"/Mirror_Duel-*-linux-x86_64.zip
  (
    cd "$out"
    files=(mirror_duel assets mirror-duel.desktop README.txt)
    [[ -f README.md ]] && files+=(README.md)
    pack_zip "$zipname" "${files[@]}"
  )

  echo "Linux AppImage: $appimage"
  echo "Linux zip:      $out/$zipname"
}

package_windows_exe() {
  local out="$ROOT/dist/windows"
  if [[ ! -f "$out/MirrorDuel.exe" ]]; then
    echo "==> Skipping Windows package (no dist/windows/MirrorDuel.exe — run ./scripts/build_windows.sh first)"
    return 0
  fi

  echo "==> Windows EXE package"
  mkdir -p "$out/assets/music"
  cp -f assets/icon.png "$out/assets/"
  cp -f assets/icon.ico "$out/assets/" 2>/dev/null || true
  cp -f assets/music/*.ogg "$out/assets/music/" 2>/dev/null || true
  cp -f README.md "$out/" 2>/dev/null || true
  cat > "$out/README.txt" <<TXT
Mirror Duel ${VERSION} — ${CODENAME}

Windows x86_64 build.
Double-click MirrorDuel.exe (or run from a terminal).
Keep any bundled .dll files next to the exe.
Keep the assets/ folder next to the exe (window icon + music/).
Saves are written under ./saves relative to the working directory.
TXT

  local zipname="Mirror_Duel-${VERSION}-windows-x86_64.zip"
  rm -f "$out/Mirror Dual.zip" "$out/Mirror Duel.zip" "$out"/Mirror_Duel-*-windows-x86_64.zip
  (
    cd "$out"
    files=(MirrorDuel.exe assets)
    shopt -s nullglob
    for f in *.dll README.md README.txt; do
      [[ -e "$f" ]] && files+=("$f")
    done
    pack_zip "$zipname" "${files[@]}"
  )

  echo "Windows package: $out/$zipname"
}

package_linux_appimage
package_windows_exe

echo
echo "Packaged artifacts:"
ls -lh dist/linux/Mirror_Duel-*.AppImage 2>/dev/null || true
ls -lh dist/windows/MirrorDuel.exe dist/windows/Mirror_Duel-*-windows-x86_64.zip 2>/dev/null || true
