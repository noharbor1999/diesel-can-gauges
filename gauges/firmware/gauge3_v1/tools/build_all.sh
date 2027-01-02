#!/bin/sh
# PC tests, then compile both sketches and copy the binaries to firmware_bins/. Run from anywhere.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; CLI=arduino-cli
HUB="esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc,USBMode=hwcdc"
# displays: PartitionScheme=custom makes the build use display/partitions.csv (7.5 MB for the program)
DISP="esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=custom,CDCOnBoot=cdc,USBMode=hwcdc"
sh "$ROOT/tools/host_hub/run.sh"
sh "$ROOT/tools/render_previews/run.sh"
for s in hub display; do
  echo "== compile $s"
  [ $s = hub ] && FQBN="$HUB" || FQBN="$DISP"
  $CLI compile --fqbn "$FQBN" --build-path "/tmp/g3b_$s" --warnings all "$ROOT/$s"
  mkdir -p "$ROOT/firmware_bins/$s"
  cp "/tmp/g3b_$s/$s.ino.bin" "/tmp/g3b_$s/$s.ino.bootloader.bin" "/tmp/g3b_$s/$s.ino.partitions.bin" "/tmp/g3b_$s/boot_app0.bin" "$ROOT/firmware_bins/$s/"
done
n=$(wc -c < "$ROOT/firmware_bins/display/display.ino.bin"); echo "display program: $n bytes of 7864320"
[ "$n" -le 7864320 ] || { echo "TOO BIG for display/partitions.csv"; exit 1; }
