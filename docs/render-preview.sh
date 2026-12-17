#!/bin/sh
# Renders docs/preview-*.png from the real user interface with made-up data
# (ESPHome host platform, headless SDL). Needs esphome and SDL2; macOS (sips).
set -eu
cd "$(dirname "$0")"
esphome compile preview.yaml > .esphome-preview.log 2>&1 || { grep -E "error|Error" .esphome-preview.log | head -40; exit 1; }
rm -f .esphome-preview.log
SNAP=.esphome/snapshots/klima-preview
rm -f "$SNAP"/*.bmp
BUILD=.esphome/build/klima-preview
PROGRAM=$(find "$BUILD" -type f \( -name program -o -name klima-preview \) -perm -u+x | head -1)
timeout 60 "$PROGRAM" > /dev/null 2>&1 || true
for page in setup-start setup-display setup-display-sun setup-place-country setup-place-city setup-unit setup-address off heating cooling fault menu menu-cooling \
            en-heating en-menu en-setup-start en-setup-display; do
  sips -s format png "$SNAP/$page.bmp" --out "preview-$page.png" > /dev/null
done
ls preview-*.png
