#!/bin/sh
# Portable single-launch entry; no device clock, firmware, save, or system changes.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$root"
disc1="${1:-$root/local/disc1.iso}"
disc2="${2:-$root/local/disc2.iso}"
bin="${TOS_RUNTIME:-$root/build/tales-symphonia}"
mkdir -p "$root/saves" "$root/cache"
if [ -f "$disc2" ]; then
    python3 "$root/tools/check_discs.py" "$disc1" "$disc2"
    export GCRT_TOS_NEXT_DISC="$disc2"
else
    python3 "$root/tools/check_discs.py" "$disc1"
    unset GCRT_TOS_NEXT_DISC
fi
export GCRT_VI=lock SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-alsa}"
exec "$bin" "$disc1" "$root/saves" "$root/cache" --draw-rate 30
