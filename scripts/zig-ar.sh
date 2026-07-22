#!/usr/bin/env bash
# Zig AR wrapper for portable Linux builds.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ZIG="$ROOT/third_party/toolchains/zig/zig"
exec "$ZIG" ar "$@"
