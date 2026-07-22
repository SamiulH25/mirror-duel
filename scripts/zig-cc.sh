#!/usr/bin/env bash
# Zig CC wrapper — older glibc target for portable Linux builds.
# Path may contain spaces; keep this as a single executable for Make's $(CC).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ZIG="$ROOT/third_party/toolchains/zig/zig"
TARGET="${MD_LINUX_GLIBC_TARGET:-x86_64-linux-gnu.2.35}"
exec "$ZIG" cc -target "$TARGET" "$@"
