#!/bin/bash
# repltest.sh <BattlezoneNative> <your disc image.iso>
# Checks the functions in game/ against the golden traces, and against the
# game's own code on random inputs. No window.
BIN=$(realpath "$1"); ISO=$(realpath "$2"); D=$(mktemp -d); export BZPSP_DATA_DIR=$D
"$BIN" --install "$ISO" --in-place > $D/setup.log 2>&1 || { cat $D/setup.log; exit 1; }
BZPSP_REPLTEST=$(realpath "$(dirname "$0")/../../port/golden") BZPSP_NO_RENDER=1 BZPSP_NO_AUDIO=1 \
  timeout -s KILL 170 "$BIN" 2>&1 | head -n 20000 > $D/log
grep -aE '\[repltest\]|stopped' $D/log | cut -c1-900; echo "log: $D/log"
[ "$(grep -ac '^\[repltest\] PASS' $D/log)" = 3 ]
