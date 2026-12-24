#!/bin/bash
# Linux build in WSL (/root/ts3) and the Deck package, under the same rules as _shared/light_build.sh: one build at a time
# (build.lock), not while a quiet lock or a timing run is up, 30 minutes of waiting behind an open FIFA Street 3 / Mario
# Odyssey, then 4 jobs at the lowest priority. After Forza 3's tools/wsl_build.sh.
# game_run.ps1 -Timing can't see compilers inside WSL, so the build is frozen while timing.lock is there.
# Git Bash, in the background: bash tools/wsl_build.sh   (75 = gave up waiting; else the build's own code)
#   MAXWAIT=5400 (s): how long it waits for its turn.
cd "$(dirname "$0")/.." || exit 2
L="$(cd ../_shared/locks && pwd)"; B="$L/build.lock"; T0=$(date +%s)
busy() {
  bash "$L/../quiet.sh" "Top Spin 3" && return 0   # a quiet lock, unless the coordinator opened a window for us
  [ -e "$L/timing.lock" ] && return 0
  [ $(( $(date +%s) - T0 )) -gt 1800 ] && return 1
  tasklist //FO CSV //NH 2>/dev/null | grep -i -q -E '"(SuperOdysseyRecomp|fifastreet3)[^"]*\.exe"' &&
    powershell -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$L/../other_game.ps1")" >/dev/null  # 0 = one really runs
}
while :; do
  O=$(sed -n 's/.* \([0-9]*\) [0-9_:]*$/\1/p' "$B" 2>/dev/null); [ -n "$O" ] && ! kill -0 "$O" 2>/dev/null && rm -f "$B"  # its build is gone
  if ! busy && ( set -o noclobber; echo "Top Spin 3 Linux $$ $(date +%d_%H:%M)" > "$B" ) 2>/dev/null; then break; fi
  [ $(( $(date +%s) - T0 )) -gt "${MAXWAIT:-5400}" ] && { echo "gave up waiting"; exit 75; }
  sleep 20
done
trap 'rm -f "$B"' EXIT INT TERM
echo "build start $(date +%T)"
export MSYS_NO_PATHCONV=1
SRC=$(wsl -d Ubuntu-24.04 -u root --exec wslpath -a "$(cygpath -m "$PWD")" < /dev/null | tr -d '\r')
in_wsl() { wsl -d Ubuntu-24.04 -u root --exec bash -c "$1" < /dev/null; }
# A session of its own, so that only this build's processes are frozen (signals go to that session id).
wsl -d Ubuntu-24.04 -u root --exec setsid --wait bash -c 'set -e
  echo $$ > /run/topspin3_build.sid; me=$$; touch "$1/work/wsl_alive"
  # Ended from outside, the Windows side can not stop this session: it ends itself when the sign of life has not changed for 60 s.
  (set +e; was=; n=0; while sleep 10; do t=$(stat -c %Y "$1/work/wsl_alive"); if [ "$t" = "$was" ]; then n=$((n + 1)); else n=0; was=$t; fi
    [ $n -ge 6 ] && pkill -KILL -s $me; done) &
  watch=$!
  bash "$1/tools/wsl_sync.sh"
  cd /root/ts3
  sed -i "s/\r\$//" tools/deck/*.sh tools/*.sh packaging/AppRun
  nice -n 19 cmake --build out/build/linux-amd64-relwithdebinfo --parallel 4
  bash tools/make_deck_package_linux.sh
  mkdir -p "$1/dist/topspin3-deck-linux"; cp -r dist/topspin3-deck-linux/. "$1/dist/topspin3-deck-linux/"
  kill $watch; rm -f /run/topspin3_build.sid' build "$SRC" < /dev/null &
W=$!; frozen=""
trap 'in_wsl "pkill -KILL -s \$(cat /run/topspin3_build.sid)"; rm -f "$B"; exit 130' INT TERM
while kill -0 $W 2>/dev/null; do
  touch work/wsl_alive
  if [ -e "$L/timing.lock" ]; then
    [ -z "$frozen" ] && in_wsl 'pkill -STOP -s $(cat /run/topspin3_build.sid)' && frozen=1 && echo "$(date +%T) frozen: a timing run"
  elif [ -n "$frozen" ]; then
    in_wsl 'pkill -CONT -s $(cat /run/topspin3_build.sid)' && frozen="" && echo "$(date +%T) goes on"
  fi
  sleep 3
done
wait $W; rc=$?; echo "build end $(date +%T) rc=$rc"; exit $rc
