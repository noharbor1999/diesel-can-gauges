#!/bin/sh
# Everything that can be tested without the boards. Usage: sh run.sh [look ...]   (names: blackout today old_iron ...)
# With names, only those looks (and blackout, today) are compiled, so a half-written look does not stop another one.
# Results in $G3_OUT (default /tmp/g3looks_<name>): <look>.png = contact sheet, <look>_diff.png = against the design
# pictures (red = only in the picture, cyan = only in the firmware), <look>/<state>.ppm = single screens.
set -e
H="$(cd "$(dirname "$0")" && pwd)"; D="$H/../../display"; O=${G3_OUT:-/tmp/g3looks${1:+_$1}}; mkdir -p "$O"
if [ $# -gt 0 ]; then SRC=""; for l in $(printf '%s\n' blackout today "$@" | sort -u); do SRC="$SRC $D/look_$l.cpp $D/fonts_$l.cpp"; done
else SRC="$D/look_*.cpp $D/fonts_*.cpp"; fi
# G3_SAN replaces the checks, for a g++ that has no address sanitizer (MinGW on Windows, see ../host_hub/run.sh). PYTHON: python3 by default.
FL="-std=c++2b -Wall -Wextra -DGFX_HOST -I$D"; SAN=${G3_SAN:--O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined}; CXX=${CXX:-g++}
sh "$H/../check_shared.sh"
$CXX $FL $SAN "$H/test_egt.cpp" -o "$O/egt" && "$O/egt"
$CXX $FL -O2 "$H/looks.cpp" "$D/ui.cpp" "$D/gfx.cpp" $SRC -o "$O/looks"
$CXX $FL $SAN "$H/looks.cpp" "$D/ui.cpp" "$D/gfx.cpp" $SRC -o "$O/looks_san"
"$O/looks_san" render "$O" "$@"
"$O/looks_san" fuzz ${G3_FUZZ:-3000} "$@"
"$O/looks" bench "$@"
${PYTHON:-python3} "$H/check.py" "$O" "$@"
