#!/bin/bash
# nettest.sh <BattlezoneNative> <your disc image.iso> [ticks]
# Two copies of the game on this machine go through the game's own lobby and
# lockstep code. No window.
BIN=$(realpath "$1"); ISO=$(realpath "$2"); T=${3:-600}; P=${PORT:-38720}; D=$(mktemp -d)
export BZPSP_NO_RENDER=1 BZPSP_NO_AUDIO=1 BZPSP_ADHOC=1 BZPSP_ADHOC_SERVER=127.0.0.1:$P BZPSP_NETTEST_TICKS=$T
for w in host join; do BZPSP_DATA_DIR=$D/$w "$BIN" --install "$ISO" --in-place > $D/$w.setup.log 2>&1 || { cat $D/$w.setup.log; exit 1; }; done
timeout -s KILL 170 "$BIN" --adhoc-server $P > $D/server.log 2>&1 & S=$!
sleep 0.5
one() { BZPSP_NETTEST=$1 BZPSP_ADHOC_MAC=$2 BZPSP_ADHOC_NICKNAME=$1 BZPSP_DATA_DIR=$D/$1 timeout -s KILL 160 "$BIN" 2>&1 | head -n 20000 > $D/$1.log; }
one host 02:11:22:33:44:0a & A=$!; one join 02:11:22:33:44:0b & B=$!
wait $A $B; kill $S 2>/dev/null
for w in host join; do echo "== $w"; grep -aE '\[nettest\]|stopped' $D/$w.log | cut -c1-220; done
h=$(grep -ah 'inputs hash' $D/host.log $D/join.log | grep PASS | sed 's/.*hash \([0-9a-f]*\).*/\1/' | sort -u | wc -l)
n=$(grep -ah 'inputs hash' $D/host.log $D/join.log | grep -c PASS)
echo "logs: $D"
[ "$h" = 1 ] && [ "$n" = 2 ] && echo "RESULT: both copies saw the same inputs on all $T ticks" || { echo "RESULT: failed"; exit 1; }
