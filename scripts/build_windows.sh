#!/usr/bin/env bash
# Cross-build Mirror Duel for Windows x86_64 using portable llvm-mingw.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

TC_DIR="$ROOT/third_party/toolchains/llvm-mingw-20260602-ucrt-ubuntu-22.04-x86_64"
if [[ ! -x "$TC_DIR/bin/x86_64-w64-mingw32-gcc" ]]; then
  echo "Missing llvm-mingw at $TC_DIR" >&2
  echo "Download/extract first (see scripts/fetch_mingw.sh)." >&2
  exit 1
fi

export PATH="$TC_DIR/bin:$PATH"
CC=x86_64-w64-mingw32-gcc
AR=x86_64-w64-mingw32-ar

OUT="$ROOT/dist/windows"
OBJ="$ROOT/build/windows/obj"
RAYLIB_WIN="$ROOT/build/windows/raylib"
mkdir -p "$OUT" "$OBJ" "$RAYLIB_WIN" "$ROOT/build/linux"

# Preserve Linux raylib static lib across the Windows rebuild.
if [[ -f "$ROOT/third_party/raylib/src/libraylib.a" ]]; then
  cp -f "$ROOT/third_party/raylib/src/libraylib.a" "$ROOT/build/linux/libraylib.a"
fi

echo "==> Building raylib (Windows static)"
# raylib's Makefile does not quote RAYLIB_RELEASE_PATH — avoid spaces in that path.
make -C "$ROOT/third_party/raylib/src" clean >/dev/null
make -C "$ROOT/third_party/raylib/src" -j"$(nproc)" \
  PLATFORM=PLATFORM_DESKTOP \
  OS=Windows_NT \
  CC="$CC" \
  AR="$AR" \
  RAYLIB_LIBTYPE=STATIC
cp -f "$ROOT/third_party/raylib/src/libraylib.a" "$RAYLIB_WIN/libraylib.a"

# Restore Linux libraylib so native `make` keeps working.
if [[ -f "$ROOT/build/linux/libraylib.a" ]]; then
  cp -f "$ROOT/build/linux/libraylib.a" "$ROOT/third_party/raylib/src/libraylib.a"
fi
# Drop Windows .o leftovers in raylib src so a later Linux rebuild is clean.
make -C "$ROOT/third_party/raylib/src" clean >/dev/null
cp -f "$ROOT/build/linux/libraylib.a" "$ROOT/third_party/raylib/src/libraylib.a" 2>/dev/null || true

CFLAGS=(-std=c11 -O2 -Wall -Wextra -I"$ROOT/src" -I"$ROOT/third_party/raylib/src" -include stddef.h)
SRCS=(
  src/main.c
  src/core/game.c
  src/core/profile.c
  src/core/settings.c
  src/audio/audio.c
  src/arena/arena_collision.c
  src/arena/arena_classic.c
  src/arena/arena_cage.c
  src/arena/arena_crown.c
  src/arena/arena_spire.c
  src/arena/arena_moats.c
  src/arena/arena_garden.c
  src/arena/arena_registry.c
  src/facet/facet.c
  src/trial/trial.c
  src/core/mastery.c
  src/fight/fight.c
  src/fight/combat.c
  src/fight/input.c
  src/fight/aim.c
  src/weapons/weapons.c
  src/nn/mlp.c
  src/rival/obs.c
  src/rival/rival.c
  src/render/render.c
  src/render/arena.c
  src/render/vfx.c
  src/render/weapon_select.c
  src/render/present.c
  src/render/controls.c
  src/render/menu.c
  src/render/pause.c
  src/render/settings_ui.c
  src/render/stats.c
  src/render/arena_select.c
  src/render/trials_ui.c
  src/render/credits.c
)

echo "==> Compiling Mirror Duel (Windows)"
OBJS=()
for src in "${SRCS[@]}"; do
  base="${src%.c}"
  base="${base//\//_}"
  obj="$OBJ/${base}.o"
  "$CC" "${CFLAGS[@]}" -c -o "$obj" "$ROOT/$src"
  OBJS+=("$obj")
done

# Embed window/explorer icon into the .exe
ICON_RC="$ROOT/assets/icon.rc"
ICON_RES="$OBJ/icon.res"
if [[ -f "$ROOT/assets/icon.ico" && -f "$ICON_RC" ]]; then
  echo "==> Embedding assets/icon.ico"
  # windres resolves ICON path relative to the .rc file's directory.
  x86_64-w64-mingw32-windres -O coff -i "$ICON_RC" -o "$ICON_RES"
  OBJS+=("$ICON_RES")
fi

EXE="$OUT/MirrorDuel.exe"
echo "==> Linking $EXE"
"$CC" "${CFLAGS[@]}" -o "$EXE" "${OBJS[@]}" \
  -L"$RAYLIB_WIN" -lraylib \
  -mwindows -lopengl32 -lgdi32 -lwinmm -lshell32 -static-libgcc

# UCRT runtime DLLs from the toolchain (needed on most Windows boxes).
for dll in libunwind.dll libc++.dll; do
  if [[ -f "$TC_DIR/x86_64-w64-mingw32/bin/$dll" ]]; then
    cp -f "$TC_DIR/x86_64-w64-mingw32/bin/$dll" "$OUT/" || true
  fi
done
# Also check ucrt / gcc runtime names if present.
for dll in "$TC_DIR"/x86_64-w64-mingw32/bin/*.dll; do
  [[ -f "$dll" ]] || continue
  base="$(basename "$dll")"
  case "$base" in
    libc++.dll|libunwind.dll|libssp*.dll|libgcc*.dll|libwinpthread*.dll|libc++abi.dll)
      cp -f "$dll" "$OUT/"
      ;;
  esac
done

# Runtime window icon (SetWindowIcon) + desktop assets
mkdir -p "$OUT/assets"
cp -f "$ROOT/assets/icon.png" "$OUT/assets/" 2>/dev/null || true
cp -f "$ROOT/assets/icon.ico" "$OUT/assets/" 2>/dev/null || true

VERSION="$(sed -n 's/.*MD_VERSION_STRING *"\([^"]*\)".*/\1/p' "$ROOT/src/core/version.h" | head -n1)"
CODENAME="$(sed -n 's/.*MD_VERSION_CODENAME *"\([^"]*\)".*/\1/p' "$ROOT/src/core/version.h" | head -n1)"
[[ -n "$VERSION" ]] || VERSION="0.0.0"
[[ -n "$CODENAME" ]] || CODENAME="dev"

cp -f "$ROOT/README.md" "$OUT/"
cat > "$OUT/README.txt" <<EOF
Mirror Duel ${VERSION} — ${CODENAME}

Windows x86_64 build.
Double-click MirrorDuel.exe (or run from a terminal).
Keep any bundled .dll files next to the exe.
Keep the assets/ folder next to the exe (window icon).
Saves are written under ./saves relative to the working directory.
EOF

# Restore a working native raylib after clean (object files wiped).
echo "==> Restoring Linux raylib objects"
make -C "$ROOT/third_party/raylib/src" -j"$(nproc)" PLATFORM=PLATFORM_DESKTOP >/dev/null

file "$EXE"
ls -lh "$OUT"
echo "Windows build ready: $OUT"
