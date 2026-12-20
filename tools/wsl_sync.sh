#!/bin/bash
# Sync the Top Spin 3 checkout into the WSL build tree for the native Linux build (Steam Deck).
# Usage (from Windows): wsl -d Ubuntu-24.04 -u root -- bash "/mnt/f/Xbox 360 Recomps/Top Spin 3/tools/wsl_sync.sh"
# Copies the sources, config and generated code; of the game only default.xex (the codegen step's
# input), never the rest of game\, work, builds or dist. The tree stays inside WSL.
set -eu
SRC="$(cd "$(dirname "$0")/.." && pwd)/"
DST=/root/ts3/
mkdir -p "$DST/game"
rsync -a --delete --exclude '/game' --exclude '/work/' --exclude '/out/' --exclude '/dist/' \
  --exclude '/third_party/rexglue-sdk/out/' --exclude '*.iso' --exclude '.git/' "$SRC" "$DST"
rsync -a "$SRC/game/default.xex" "$DST/game/"
du -sh "$DST"
