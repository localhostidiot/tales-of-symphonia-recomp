#!/bin/sh
# Tales of Symphonia GKD Pixel 2 release. Keep saved games separate from versions.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
release="$root/bin-20261224-fifo-scv-layout"
disc="$root/disc1.iso"
export SDL_GAMECONTROLLERCONFIG='19000000010000000221000000010000,gkd_pixel2_joypad,a:b0,b:b1,x:b3,y:b2,back:b8,start:b9,leftshoulder:b4,rightshoulder:b5,dpup:b10,dpdown:b11,dpleft:b12,dpright:b13,lefttrigger:b6,righttrigger:b7,-lefty:b10,+lefty:b11,-leftx:b12,+leftx:b13,crc:d243,platform:Linux,'
export SDL_JOYSTICK_HIDAPI=0
unset TOS_QA_EXEC_THP TOS_QA_AUDIO_DRY TOS_QA_BATTLE_FORMATION TOS_QA_BATTLE_RNG TOS_QA_BATTLE_PAD_TICKS TOS_QA_REVERB_CHUNK_STATS TOS_QA_GX_QUEUE_PRESSURE
mode=performance
bin="$release/tales-symphonia-performance"
unset TOS_QA_LZX_REPLAY_TEST TOS_QA_LZX_PROBE TOS_QA_SNOW_PROBE
export TOS_QA_EXEC_THP=1 TOS_QA_KEEP_THP=1 TOS_QA_SOUND_WAIT=1 TOS_QA_LZX_NATIVE=1 TOS_QA_SNOW_MATRIX=1 TOS_GENERAL_MATRIX=1
unset TOS_VEC_CROSS_FAST TOS_GX_BATCH_RAM
cache="$root/cache-20261224-fifo-scv-layout"
test -r "$disc" && test -x "$bin" && test -r "$release/disc1.cfg" || {
    printf '%s\n' 'Tales of Symphonia: missing Disc 1, runtime, or configuration.' >&2
    exit 1
}
mkdir -p "$root/saves" "$cache"
unset GCRT_DSP_LLE GCRT_FAST_DISC GCRT_TOS_DISC_RATE GCRT_TOS_QA_LID_FILE GCRT_TOS_QA_NEXT_DISC GCRT_TOS_NEXT_DISC GCRT_DYNAMIC_RESOLUTION
unset TOS_QA_PAD_FILE TOS_QA_MIXED_CFG TOS_QA_REPORT_AT TOS_QA_TEXTURE_LOG TOS_QA_TEXTURE_LOG_TEST_KEYS TOS_QA_DYN_TEST TOS_QA_RENDER_DIVISOR GCRT_COPY_SYNC SDL_JOYSTICK_DEVICE
# Runtime switches matched to the color-corrected hardware tests.
test "${TOS_DISC_READ:-original}" = original || export GCRT_TOS_DISC_RATE=3
test ! -r "$root/disc2.iso" || export GCRT_TOS_NEXT_DISC="$root/disc2.iso"
unset TOS_QA_PRESENT_CAP TOS_QA_CADENCE_CAP TOS_QA_ACTOR_GATE TOS_QA_FRESH_PRESENT TOS_QA_ADAPTIVE_CADENCE TOS_QA_WORLD_CLOCK TOS_QA_INLINE_RELOC TOS_QA_TRIANGLE_FAST GCRT_NOMIX
unset TOS_QA_COPYDISP_LR TOS_QA_FRAME_ANCESTOR_LR TOS_QA_GLYPH_STATS
unset TOS_QA_SYNC_BATTLE TOS_QA_MOVIE_TIMER_PROBE TOS_QA_MOVIE_PRODUCER_PROBE TOS_QA_MOVIE_PROGRESS TOS_QA_PROFILE_BATTLE
export GCRT_VI=lock TOS_PIXEL2_LABELS=1 TOS_OBSERVE_BATTLE=1 TOS_QA_WORLD_NATIVE_30=1 TOS_QA_TOWN_NATIVE_30=1
export TOS_QA_BATTLE_CATCHUP=1 TOS_QA_GX_SUBMIT_OWN=1 TOS_QA_GX_GENERATIONS=1 TOS_QA_REUSE_SMALL_TEXTURES=1 TOS_QA_AX_NEON=1 TOS_QA_AX_REVERB_RAW=1
export TOS_VIDEO_EXACT=1 TOS_QA_HVQM_NATIVE=1 TOS_QA_MOVIE_REPACK=1 TOS_QA_MOVIE_AI_CADENCE=1 TOS_QA_MOVIE_CATCHUP=1 TOS_QA_MOVIE_SPIN=1
unset TOS_QA_AX_WORKER
test "${TOS_AUDIO_WORKER:-on}" = off || export TOS_QA_AX_WORKER=1
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-alsa} SDL_JOYSTICK_HIDAPI=0
export MESA_SHADER_CACHE_DIR="${MESA_SHADER_CACHE_DIR:-$cache}" XDG_CACHE_HOME="${XDG_CACHE_HOME:-$cache}"
# Firmware declares both memory frequencies. Only raise the stock capped OPP while
# this game runs. Request stock CPU maximum (1.512 GHz) while playing; no voltage, GPU or firmware changes.
M=/sys/class/devfreq/dmc
raised=0
C=/sys/devices/system/cpu/cpufreq/policy0
cpu_raised=0
old_governor=$(cat "$C/scaling_governor" 2>/dev/null || true)
restore_performance() {
    if [ "$cpu_raised" = 1 ] && [ "$(cat "$C/scaling_governor" 2>/dev/null || true)" = performance ]; then
        printf '%s\n' "$old_governor" > "$C/scaling_governor" || true
    fi
    if [ "$raised" = 1 ] && [ "$(cat "$M/max_freq" 2>/dev/null || true)" = 1056000000 ]; then
        printf '328000000\n' > "$M/max_freq" || true
    fi
}
trap 'restore_performance' EXIT
game=0
watch=0
signal_exit() {
    if [ "$game" -gt 0 ]; then kill -TERM "$game" 2>/dev/null || true; fi
    restore_performance
    exit 130
}
trap signal_exit HUP INT TERM
if [ "${TOS_MEMORY_PROFILE:-performance}" != original ] &&
   test -w "$M/max_freq" &&
   [ "$(cat "$M/max_freq" 2>/dev/null || true):$(cat "$M/min_freq" 2>/dev/null || true):$(cat "$M/governor" 2>/dev/null || true)" = 328000000:328000000:performance ] &&
   grep -qw 1056000000 "$M/available_frequencies"; then
    raised=1
    if ! printf '1056000000\n' > "$M/max_freq"; then raised=0; fi
    if [ "$raised" = 1 ] && [ "$(cat "$M/cur_freq" 2>/dev/null || true)" != 1056000000 ]; then
        restore_performance; raised=0
    fi
fi
if [ "${TOS_CPU_PROFILE:-performance}" != original ] &&
   [ "$old_governor" = ondemand ] &&
   test -w "$C/scaling_governor" &&
   [ "$(cat "$C/scaling_max_freq" 2>/dev/null || true)" = 1512000 ] &&
   grep -qw 1512000 "$C/scaling_available_frequencies" &&
   grep -qw performance "$C/scaling_available_governors" &&
   [ "$(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null || printf 65000)" -lt 60000 ]; then
    cpu_raised=1
    if ! printf 'performance\n' > "$C/scaling_governor"; then cpu_raised=0; fi
    if [ "$cpu_raised" = 1 ] && [ "$(cat "$C/scaling_governor" 2>/dev/null || true)" != performance ]; then
        restore_performance; cpu_raised=0
    fi
fi
cd "$release"
printf 'Startup mode: %s\n' "$mode" > "$root/last-run.log"
printf 'Memory performance mode: %s, max=%s cur=%s temperature=%s\n' "$raised" "$(cat "$M/max_freq" 2>/dev/null || true)" "$(cat "$M/cur_freq" 2>/dev/null || true)" "$(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null || true)" >> "$root/last-run.log"
printf 'CPU performance mode: %s, governor=%s max=%s cur=%s\n' "$cpu_raised" "$(cat "$C/scaling_governor" 2>/dev/null || true)" "$(cat "$C/scaling_max_freq" 2>/dev/null || true)" "$(cat "$C/scaling_cur_freq" 2>/dev/null || true)" >> "$root/last-run.log"
"$bin" "$disc" "$root/saves" "$cache" --draw-rate 30 >> "$root/last-run.log" 2>&1 &
game=$!
if [ "$raised" = 1 ] || [ "$cpu_raised" = 1 ]; then
    # This watcher also restores frequency if the parent is killed and the game exits.
    # If the device becomes hot, reduce frequency but don't terminate a player mid-save.
    (
        while kill -0 "$game" 2>/dev/null; do
            temp=$(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null || printf 0)
            if [ "$temp" -ge 65000 ]; then
                printf 'CPU and memory performance modes released due to temperature.\n' >> "$root/last-run.log"
                restore_performance
                break
            fi
            sleep 5
        done
        restore_performance
    ) &
    watch=$!
fi
rc=0; wait "$game" || rc=$?
restore_performance
if [ "$watch" -gt 0 ]; then kill "$watch" 2>/dev/null || true; fi
trap - EXIT
exit "$rc"
