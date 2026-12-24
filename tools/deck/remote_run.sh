#!/bin/bash
# Run a test script on the Steam Deck from the PC and fetch its log and snaps (Git Bash).
# Usage: tools/deck/remote_run.sh <name> <script.txt> [extra --flags...]
#   SAVE=1 starts from the package's save_fresh_profile folder (a copy of a work/saves/ folder).
#   CACHE_ROOT=<dir> a shader cache of its own (relative to the package; a new one = a cold run).
#   CHECK_ONLY=1 only waits until no other game or build runs on the Deck, then stops.
#   Lines "OVERLAP <time> <program>" in the output: another game or build ran meanwhile, so the run is no result.
#   RUN=run_native.sh | run_nested.sh another starter than run.sh (Proton); run_nested.sh for scripts with window input.
#   MAX_SECONDS=600 the longest a run may take: the Deck itself stops it then ("TIME LIMIT" in the output: no result).
#   RUN_ENV=NAME=value one more variable for the game (e.g. MESA_SHADER_CACHE_DISABLE=true: no driver cache).
# The run is a transient user service (systemd-run --user), so it survives the SSH session ending
# (setsid nohup does not). Results land in work/runs/<name>.log and work/snaps/<name>/.
set -eu
cd "$(dirname "$0")/../.."
[ -f tools/deck/deck.local ] && . tools/deck/deck.local
DECK="${DECK:-deck@steamdeck}"
DEST="${DEST:-topspin3}"
NAME="$1"; SCRIPT="$2"; shift 2
EXTRA=$(printf ' %q' "$@")
SAVE_ENV=""
MAX_SECONDS="${MAX_SECONDS:-600}"
[ "${SAVE:-}" = "1" ] && SAVE_ENV="-E SAVE=\$HOME/topspin3/save_fresh_profile"
# Before every run: nobody else's game or build on the Deck, and no topspin3 either (it may be the owner's). Two games
# at once ran it out of graphics memory and hung its driver (2026-12-21). Waits up to 30 minutes, then gives up (75).
# By program name (15 characters at most), not by command line: a helper script that only mentions a game isn't one.
# reaper = Steam's own starter: a game started from the Deck's library, so somebody plays. PLAYED (deck.local) = more names that end a run, separated by |.
PLAYED="reaper${PLAYED:+|$PLAYED}"
OTHERS="SuperOdyssey|fifastreet|forza3|knights|graw|$PLAYED|clang|cc1plus|ld[.]lld"
for i in $(seq 1 121); do
  running=$(ssh "$DECK" 'ps -eo comm=') || { echo "the Deck can't be asked what runs on it: no run"; exit 75; }
  other=$(echo "$running" | grep -E "^($OTHERS|topspin)" | sort -u | tr '\n' ' ' || true)
  [ -z "$other" ] && break
  [ "$i" -eq 121 ] && { echo "the Deck is busy: $other"; exit 75; }
  [ "$i" -eq 1 ] && echo "waiting for the Deck: $other"
  sleep 15
done
[ "${CHECK_ONLY:-}" = "1" ] && { echo "the Deck is free"; exit 0; }
# Leftover wineserver/winedevice/xalia from the previous run in our own prefix keep ~50% of a core busy
# and skew benchmarks: kill only processes whose environment names our prefix (topspin3-proton).
ssh "$DECK" 'for p in $(pgrep -u "$(id -u)"); do tr "\0" "\n" 2>/dev/null < /proc/$p/environ | grep -q "^STEAM_COMPAT_DATA_PATH=.*topspin3-proton" && kill -9 $p 2>/dev/null; done; sleep 2' || true
ssh "$DECK" "t0=\$(date +%s); cd ~/$DEST && rm -rf userdata-$NAME snaps/$NAME && \
  systemd-run --user --unit=ts3-$NAME --collect -p RuntimeMaxSec=$MAX_SECONDS -p TimeoutStopSec=10 --working-directory=\$HOME/$DEST \
    -E DISPLAY=:0 -E XDG_RUNTIME_DIR=/run/user/\$(id -u) $SAVE_ENV ${CACHE_ROOT:+-E CACHE_ROOT=$CACHE_ROOT} ${RUN_ENV:+-E $RUN_ENV} \
    bash -c 'tools/deck/${RUN:-run.sh} $NAME $SCRIPT$EXTRA > runs/$NAME.out 2>&1' >/dev/null && \
  for i in \$(seq 1 $((MAX_SECONDS / 3 + 20))); do systemctl --user is-active -q ts3-$NAME || break; \
    o=\$(ps -eo comm= | grep -E '^($OTHERS)' | sort -u | tr '\\n' ' '); \
    [ -n \"\$o\" ] && echo \"OVERLAP \$(date +%T) \$o\"; \
    echo \"\$o\" | grep -qE '(^| )($PLAYED)' && { echo 'THE DECK IS IN USE: run ended, no result'; systemctl --user stop ts3-$NAME; break; }; sleep 3; done; \
  [ \$((\$(date +%s) - t0)) -ge $MAX_SECONDS ] && echo 'TIME LIMIT: stopped after $MAX_SECONDS s, no result'; \
  systemctl --user stop ts3-$NAME 2>/dev/null; \
  cat runs/$NAME.out"
mkdir -p work/runs "work/snaps/$NAME"
scp -q "$DECK:$DEST/runs/$NAME.post.txt" "work/runs/$NAME.post.txt" 2>/dev/null || true
scp -q "$DECK:$DEST/runs/$NAME.log" "work/runs/$NAME.log" || true
scp -q "$DECK:$DEST/runs/$NAME.do_*.toml" work/runs/ 2>/dev/null || true
scp -q "$DECK:$DEST/runs/$NAME.mon.txt" "work/runs/$NAME.mon.txt" 2>/dev/null || true
scp -q -r "$DECK:$DEST/snaps/$NAME/." "work/snaps/$NAME/" 2>/dev/null || true
python -c "import glob,os;from PIL import Image;fs=glob.glob('work/snaps/$NAME/*.bmp');[(Image.open(f).save(f[:-4]+'.png'),os.remove(f)) for f in fs];print(f'snaps: {len(fs)}')"
