#!/bin/bash
# Builds what the kills scenario needs: build/measure (this repository's timing wrapper) and the example bot
# of d2-headless-bot-api at its pinned commit (build/bot-api/build/simple_bot). Run scripts/build_redivivus.sh first:
# the bot is linked against the same Redivivus build as the bench (the two repositories pin the same commit).
# Overrides: REDIVIVUS_SRC, REDIVIVUS_BUILD (as in build.sh), BOT_API_SRC (your own bot API checkout), CXX.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
CXX=${CXX:-clang++}
mkdir -p "$ROOT/build"
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -I"$ROOT/src" "$ROOT/src/measure.cpp" "$ROOT/src/measure_report.cpp" -o "$ROOT/build/measure"
"$ROOT/scripts/fetch_bot_api.sh"
BOT=${BOT_API_SRC:-$ROOT/build/bot-api}
REDIVIVUS_SRC=${REDIVIVUS_SRC:-$ROOT/third_party/redivivus} REDIVIVUS_BUILD=${REDIVIVUS_BUILD:-$ROOT/build/redivivus} CXX=$CXX \
  "$BOT/scripts/build.sh"
ls -la "$ROOT/build/measure" "$BOT/build/simple_bot"
