#!/bin/bash
# Run the native Linux build of topspin3 on the Steam Deck (no Proton), optionally with a test
# input script. Same interface as run.sh:
#   tools/deck/run_native.sh [name] [input_script.txt] [extra --flags...]
# Game files: game/ next to the binary, or a link to the Proton package's copy (GAME=<dir>, default
# ~/topspin3/game). Saves/caches go to userdata-<name>/ (fresh per run unless SAVE=<folder>), snaps
# to snaps/<name>/, the log to runs/<name>.log. Needs a display (DISPLAY=:0;
# run_nested.sh gives it one of its own, for scripts with window input).
# CACHE_ROOT=<dir> uses another shader/pipeline cache (default cache/ in the package).
set -u
cd "$(dirname "$0")/../.." || exit 1
PKG="$PWD"
NAME="${1:-play}"
SCRIPT="${2:-}"
shift $(( $# > 2 ? 2 : $# ))
[ -e game ] || ln -s "${GAME:-$HOME/topspin3/game}" game
mkdir -p runs snaps
export DISPLAY="${DISPLAY:-:0}"
export LD_LIBRARY_PATH="$PKG${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

ARGS=()
if [ -n "$SCRIPT" ]; then
  UD="$PKG/userdata-$NAME"
  [ -e "$UD" ] && { echo "$UD exists; pick another name"; exit 1; }
  mkdir -p "$UD" "snaps/$NAME"
  [ -n "${SAVE:-}" ] && cp -r "$SAVE"/. "$UD"/
  ARGS+=("--input_script=$PKG/$SCRIPT" "--user_data_root=$UD" "--cache_root=${CACHE_ROOT:-$PKG/cache}"
         "--input_script_snap_dir=$PKG/snaps/$NAME")
fi
echo "run $NAME (native): $(date +%T)"
rm -f "runs/$NAME.mon.txt"
# NO_MONITOR=1: skip the thread monitor (its /proc reads every few s can stall the game).
[ -z "${NO_MONITOR:-}" ] && bash tools/deck/monitor.sh "runs/$NAME.mon.txt" 4 &
# A script with "snap do_..." lines sends keys, mouse and window sizes too.
[ -n "$SCRIPT" ] && grep -q "snap do_" "$SCRIPT" && bash tools/deck/post_input.sh "$NAME" > "runs/$NAME.post.txt" 2>&1 &
START=$(date +%s)
# No test on the Deck vibrates (owner, 2026-12-21): last, so nothing before it wins. A run that saves its settings writes
# this too, and Defaults turns it on again, so a run with a test pad also leaves the Deck's own controller out.
case " $* " in *hid_virtual_pad=*)
  export SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="${SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT:-0x045e/0x02ea,0x045e/0x028e,0x054c/0x0ce6,0x054c/0x09cc,0x057e/0x2009}";;
esac
# hid_log_rumble shows in the log what the game asked for; a test pad logs what reached it ("[vpad] rumble").
set -- "$@" --hid_log_rumble=true --hid_rumble_enabled=false
echo "vibration off: ${*: -2}"
"$PKG/topspin3" "${ARGS[@]}" "$@" > "runs/$NAME.stdout.txt" 2>&1
echo "exit $? at $(date +%T)"
LOG=$(find "$PKG" "$PKG/userdata-$NAME" -maxdepth 2 -name "*.log" -newermt "@$START" 2>/dev/null | grep -v "/runs/" | head -1)
[ -n "$LOG" ] && cp "$LOG" "runs/$NAME.log" && echo "log: runs/$NAME.log ($LOG)"
grep -E "input_script:.*(phase|quit)|critical|FATAL|frame stats" "runs/$NAME.log" 2>/dev/null | tail -5
