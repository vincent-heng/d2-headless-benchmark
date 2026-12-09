#!/bin/bash
# Fetches d2-headless-bot-api at the pinned commit into build/bot-api (or into $BOT_API_SRC), without its
# submodules: the Redivivus build of this repository is shared with it by build_kills.sh.
# The pin is the head of the bot API's main branch when the kills scenario was added. Move it together with
# the Redivivus pin (both repositories must build the same Redivivus commit) and with the README.
set -euo pipefail
BOT_API_COMMIT=754f7f1483208248ee014fdadbdcb33663ff06c2
BOT_API_URL=${BOT_API_URL:-https://github.com/vincent-heng/d2-headless-bot-api.git}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
DIR=${BOT_API_SRC:-$ROOT/build/bot-api}
if [ -n "${BOT_API_SRC:-}" ]; then
  [ -f "$DIR/scripts/build.sh" ] || { echo "BOT_API_SRC=$DIR is not a d2-headless-bot-api checkout" >&2; exit 1; }
  echo "using your own checkout $DIR (not checked against the pin $BOT_API_COMMIT)"
  exit 0
fi
HAVE=$(git -C "$DIR" rev-parse HEAD 2> /dev/null || true)
if [ "$HAVE" == "$BOT_API_COMMIT" ]; then
  echo "bot API already at $BOT_API_COMMIT in $DIR"
  exit 0
fi
mkdir -p "$DIR"
git -C "$DIR" init -q
git -C "$DIR" remote remove origin 2> /dev/null || true
git -C "$DIR" remote add origin "$BOT_API_URL"
git -C "$DIR" fetch -q --depth 1 origin "$BOT_API_COMMIT"
git -C "$DIR" -c advice.detachedHead=false checkout -q --force FETCH_HEAD
HAVE=$(git -C "$DIR" rev-parse HEAD)
echo "bot API at $HAVE in $DIR"
