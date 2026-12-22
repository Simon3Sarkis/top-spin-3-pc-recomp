#!/bin/bash
# On the Deck (or any Linux PC): the Linux release run the way RecompLauncher runs it, from an unpacked
# folder with APPIMAGE unset, RECOMPLAUNCHER=1 and RECOMPLAUNCHER_DATA={install}/recompdata, started from
# another folder. Passes if every file the game wrote is under recompdata.
#   tools/deck/launcher_test_linux.sh <release.tar.gz> <game folder or .iso> [seconds]
# Run 1: scripted boot to the main menu and quit. Run 2: unscripted, with the launcher's
# {data}/topspin3.user.toml holding game_data_root (as the launcher writes it), stopped by its pid.
set -u
TAR="$(readlink -f "$1")"; GAME="$(readlink -f "$2")"; SECS="${3:-60}"
T="$HOME/ts3-rltest"; rm -rf "$T"; mkdir -p "$T"
tar -C "$T" -xzf "$TAR"
I="$(ls -d "$T"/topspin3-*/ | head -1)"; I="${I%/}"
mkdir -p "$I/recompdata"
touch "$T/.start"; sleep 1
cat > "$T/boot.txt" <<'S'
0 log boot
5000 pressuntil START 3000 40 660 127 4 4 30 120000
+3000 snap menu
+500 quit
S
cd /tmp
env -u APPIMAGE DISPLAY="${DISPLAY:-:0}" RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$I/recompdata" RECOMPLAUNCHER_MODE=desktop \
  "$I/AppRun" --ts3_setup=false --game_data_root="$GAME" --input_script="$T/boot.txt" \
  --input_script_snap_dir="$I/recompdata/snaps" --hid_rumble_enabled=false > "$T/run1.out" 2>&1
echo "run 1 exit $?"
printf 'game_data_root = "%s"\n' "$GAME" > "$I/recompdata/topspin3.user.toml"
env -u APPIMAGE DISPLAY="${DISPLAY:-:0}" RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$I/recompdata" RECOMPLAUNCHER_MODE=desktop \
  "$I/AppRun" --ts3_setup=false --hid_rumble_enabled=false > "$T/run2.out" 2>&1 &
P=$!; sleep "$SECS"
G=$(pgrep -P "$P" -x topspin3 || echo "$P"); kill "$G" "$P" 2>/dev/null; sleep 3; kill -9 "$G" "$P" 2>/dev/null
echo "run 2 stopped (pid $G)"
echo "--- written outside recompdata (must be empty):"
find "$I" -newer "$T/.start" -type f ! -path "$I/recompdata/*"
find "$HOME/.local/share/topspin3" -newer "$T/.start" -type f 2>/dev/null
echo "--- recompdata:"
find "$I/recompdata" -maxdepth 2 | sed "s|$I/||" | head -30
echo "--- logs:"
ls -la "$I/recompdata/logs" 2>/dev/null
grep -h -E "Setup: game|RecompLauncher:|shader preparation|phase|quit" "$I"/recompdata/logs/*.log 2>/dev/null | cut -c1-200 | tail -8
