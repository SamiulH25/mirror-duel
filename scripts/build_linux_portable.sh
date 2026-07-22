#!/usr/bin/env bash
# Build a portable Linux binary targeting glibc 2.35 (Ubuntu 22.04 baseline).
# Host CachyOS/bleeding-edge glibc binaries will NOT run on Fedora/older distros;
# this script rebuilds raylib + Mirror Duel with Zig's glibc target.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

ZIG="$ROOT/third_party/toolchains/zig/zig"
if [[ ! -x "$ZIG" ]]; then
  echo "Missing Zig at $ZIG" >&2
  echo "Fetch: https://ziglang.org/download/ (linux x86_64) → third_party/toolchains/zig/" >&2
  exit 1
fi

# Make does not quote $(CC); project path may contain spaces — use a space-free wrapper dir.
WRAP_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/mirror-duel-build"
mkdir -p "$WRAP_DIR"
cat > "$WRAP_DIR/zig-cc" <<EOF
#!/usr/bin/env bash
# System headers/libs for X11/GL; Zig supplies glibc 2.35-compatible CRT.
exec $(printf '%q' "$ZIG") cc -target x86_64-linux-gnu.2.35 \\
  -isystem /usr/include -L/usr/lib64 -L/usr/lib "\$@"
EOF
cat > "$WRAP_DIR/zig-ar" <<EOF
#!/usr/bin/env bash
exec $(printf '%q' "$ZIG") ar "\$@"
EOF
chmod +x "$WRAP_DIR/zig-cc" "$WRAP_DIR/zig-ar"
CC_WRAP="$WRAP_DIR/zig-cc"
AR_WRAP="$WRAP_DIR/zig-ar"

ZIG_VER="$("$ZIG" version 2>/dev/null || echo '?')"
echo "==> Portable Linux build (glibc 2.35 via Zig ${ZIG_VER})"

# Wipe host-built raylib objects so we don't mix ABIs.
make -C "$ROOT/third_party/raylib/src" clean >/dev/null 2>&1 || true
rm -f "$ROOT/third_party/raylib/src/libraylib.a"
find "$ROOT/src" -name '*.o' -delete
rm -f "$ROOT/mirror_duel"

make -C "$ROOT/third_party/raylib/src" -j"$(nproc)" \
  PLATFORM=PLATFORM_DESKTOP \
  CC="$CC_WRAP" \
  AR="$AR_WRAP"

make -j"$(nproc)" CC="$CC_WRAP"

echo "==> Verifying glibc requirement"
if command -v readelf >/dev/null 2>&1; then
  echo "    GLIBC versions referenced:"
  readelf -V "$ROOT/mirror_duel" | sed -n 's/.*Name: \(GLIBC_[0-9.]*\).*/\1/p' | sort -u -t_ -k2 -V
fi

file "$ROOT/mirror_duel"
ldd "$ROOT/mirror_duel" || true
echo "Portable binary ready: $ROOT/mirror_duel"
