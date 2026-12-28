#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
base="$here/../.."
binary="$(mktemp)"
trap 'rm -f "$binary"' EXIT
g++ -std=c++11 -Wall -Wextra -Werror -I"$here" -I"$base/include" "$base/src/main.cpp" "$base/src/safestate.cpp" "$base/src/icons.cpp" "$here/test.cpp" -o "$binary"
"$binary"
