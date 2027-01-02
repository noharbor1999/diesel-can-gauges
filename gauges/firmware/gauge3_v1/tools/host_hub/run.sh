#!/bin/sh
# Test the real hub.ino on a PC, with stand-ins for the Arduino core and no truck.
set -e
# G3_SAN replaces the checks, for a g++ that has no address sanitizer (MinGW on Windows):
#   G3_SAN="-O1 -g -fsanitize=undefined -fsanitize-undefined-trap-on-error" sh run.sh
H="$(cd "$(dirname "$0")" && pwd)"; O=${G3_OUT:-/tmp/g3looks}; mkdir -p "$O"
SAN=${G3_SAN:--O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined}
${CXX:-g++} -std=c++2b -Wall -Wextra $SAN -I"$H/mock" -I"$H/../../hub" "$H/test_hub.cpp" -o "$O/hub" && "$O/hub"
