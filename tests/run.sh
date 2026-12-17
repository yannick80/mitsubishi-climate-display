#!/bin/sh
# Host tests: protocol (unit tests), then the network client against the
# simulated air conditioner tests/fake_aircon.py. Nothing here talks to a real unit.
set -eu
cd "$(dirname "$0")/.."
OUT=${OUT:-$(mktemp -d)}
C=components/mhi_aircon
CXX=${CXX:-c++}
python3 tests/check_i18n.py   # every German text has its English
FLAGS="-std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined"
$CXX $FLAGS tests/test_core.cpp $C/protocol.cpp $C/tables.cpp $C/i18n.cpp -o "$OUT/test_core"
"$OUT/test_core"
$CXX $FLAGS tools/livecheck.cpp $C/protocol.cpp $C/tables.cpp $C/i18n.cpp $C/client.cpp $C/transport_posix.cpp -o "$OUT/livecheck"

# Until the simulation listens (its first line), at most 15 s: a fixed second was too short
# for a cold Python start on the CI runner.
wait_device() {
  n=0
  until grep -q "fake aircon on" "$1" 2>/dev/null; do
    n=$((n + 1))
    [ $n -le 150 ] || { echo "the simulation did not start:"; cat "$1"; return 1; }
    sleep 0.1
  done
}

fails=0
run() {  # name, device mode, seconds, set, expected text …
  name=$1 mode=$2 seconds=$3 set=$4
  shift 4
  if [ "$mode" = none ]; then
    : > "$OUT/device.log"; pid=""
  else
    python3 tests/fake_aircon.py 16443 $mode > "$OUT/device.log" 2>&1 &
    pid=$!
    wait_device "$OUT/device.log" || { fails=1; kill $pid 2>/dev/null; return; }
  fi
  AC_HOST=127.0.0.1 AC_PORT=16443 AC_SECONDS=$seconds AC_SET=$set AC_SET2=${SET2:-} "$OUT/livecheck" > "$OUT/client.log" 2>&1 || true
  [ -z "$pid" ] || { kill $pid 2>/dev/null; wait $pid 2>/dev/null || true; }
  cat "$OUT/device.log" >> "$OUT/client.log"
  for want in "$@"; do
    if ! grep -q -e "$want" "$OUT/client.log"; then
      echo "FAILED $name: no \"$want\" in:"; cat "$OUT/client.log"; fails=1; return
    fi
  done
  echo "ok  $name"
}
run "values"       ""     3 ""                          "aus auto Soll=23.0" "innen=25.70 außen=10.0" "online=1" "scheme=http" "WF-RAC-HTTPS 025/200"
run "write"        ""     4 "power=1,mode=heat,setpoint=22.5,fan=3" \
                                                        "registered V1 remote=0 tz=Europe/Berlin" "command #1 ok" "an heizen Soll=22.5 Lüfter=3"
run "vanes"        ""     4 "ud=2,lr=6,3d=0"            "command #1 ok" "UD=2 LR=6 3D=0"
run "3d auto"      ""     4 "3d=1"                      "command #1 ok" "3D=1"
run "v2 firmware"  v2     4 "setpoint=25"               "registered V2" "command #1 ok" "Soll=25.0"
run "write lock"   locked 10 "setpoint=24"              "command refused: write lock" "neuer Versuch" "command #1 ok" "Soll=24.0"
run "slots full"   full   4 "setpoint=24"               "register refused: full" "Anmeldeplätze belegt" "Soll=23.0"
SET2=setpoint=26 run "firmware update" update 10 "setpoint=24" \
                                                        "registered V1" "command #1 ok" "firmware updated to 033/222" \
                                                        "Neue Firmware der Klimaanlage: 033/222" "registered V2" "command #2 ok" "Soll=26.0"
run "nobody there" none   2 ""                          "no state online=0"
exit $fails
