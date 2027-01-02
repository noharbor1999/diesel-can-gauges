#!/bin/sh
# Test the real hub.ino on a PC, with stand-ins for the Arduino core and no truck.
set -e
H="$(cd "$(dirname "$0")" && pwd)"; O=${G3_OUT:-/tmp/g3looks}; mkdir -p "$O"
g++ -std=c++2b -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I"$H/mock" -I"$H/../../hub" "$H/test_hub.cpp" -o "$O/hub" && "$O/hub"
