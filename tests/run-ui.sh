#!/bin/sh
# The real user interface (ESPHome host platform, headless SDL) against the
# simulated air conditioner: setup by IP, keys, menu. The Wi-Fi is simulated.
set -eu
cd "$(dirname "$0")"
esphome compile ui-test.yaml > .esphome-ui.log 2>&1 || { grep -E " error|Error" .esphome-ui.log | head -40; exit 1; }
rm -f .esphome-ui.log
PROGRAM=$(find .esphome/build/klima-ui-test -type f \( -name program -o -name klima-ui-test \) -perm -u+x | head -1)
TESTS=$(pwd)
HOME=$(mktemp -d)   # the settings are stored below it
export HOME
python3 "$TESTS/fake_aircon.py" 16443 > "$HOME/device.log" 2>&1 &
pid=$!
n=0  # until the simulation listens (its first line), at most 15 s
until grep -q "fake aircon on" "$HOME/device.log" 2>/dev/null; do
  n=$((n + 1))
  [ $n -le 150 ] || { echo "the simulation did not start:"; cat "$HOME/device.log"; exit 1; }
  sleep 0.1
done
cd "$HOME"
timeout 120 "$TESTS/$PROGRAM" > "$HOME/log" 2>&1 || true
kill $pid 2>/dev/null; wait $pid 2>/dev/null || true
grep -E "^(ok|FAILED)" "$HOME/log" || true
grep -q "ALL DONE" "$HOME/log" || { tail -25 "$HOME/log"; echo "-- device:"; cat "$HOME/device.log"; exit 1; }
echo "-- device:"; cat "$HOME/device.log"
