# December 24: transition audio recovery and save/disc correctness

This source-only follow-up records the latest installed GKD Pixel 2 runtime changes. It extends the earlier input and AX overload safeguards. The developer confirmed the residual transition buzz appears resolved in a physical playtest. It does not establish a universal performance or compatibility guarantee.

## Audio

The 32 kHz AX DMA path can replay the same 160-frame (5 ms) block while the previous interrupt is pending. During a critical section, forcing interrupt delivery would risk changing guest behavior. The guard verifies the exact PCM payload, DMA address, submission generation and pending previous interrupt before suppressing stale nonzero replays. Once a confirmed burst begins, suppression continues only until fresh data or a new descriptor arrives. It leaves block lengths, interrupts, rate and game timing unchanged. Fresh data passes unchanged apart from a one-millisecond fade after a confirmed gap. Movie refills and other rates are excluded. This addresses erroneous replay; it is not a general audio mute.

The host push ring also supports configurable capacity and initial reserve, recovers its reserve after an actual underrun and fades the boundary of existing samples over at most two milliseconds. Optional high-water drift correction trims one minimally discontinuous stereo frame instead of overflowing a whole guest block. No missing samples are synthesized. The buffer settings trade audio latency for reduced short-read risk. The earlier clipping safeguard remains independent.

## Disc and memory card

- Repeated virtual disc swaps retain both disc handles, reset the queued state when the lid closes, and use a request generation to prevent an old timeout cancelling a newer request.
- If a valid asynchronous memory card snapshot fails to write, preserve it for retry during normal shutdown. A later successful snapshot clears any stale retry; a failed write never replaces a previously valid file.

## Source integration

These are incremental patches for the **research runtime**, not the separately buildable root baseline. The pinned production Gekko and Starlet commits are listed in the root dependencies.json. The current production frontend snapshot already includes the earlier December 24 input safeguard; only apply it separately if starting from a pre-safeguard copy.

- Apply dsp-stale-replay.patch and disc-repeat.patch at the root of this repository; copy ax-replay-guard.hpp beside the DSP worker implementation. These target the existing production hook snapshots.
- Apply frontend-audio-buffer.patch at the root of this repository to the existing input-corrected frontend snapshot.
- Apply memory-card-retry.patch at the pinned Gekko source root, and host-audio-recovery.patch at the pinned Starlet source root.
- Rebuild the integrated production runtime with the existing local translation and link configuration. No original game data or translated game code is provided.

The tested launcher settings, in addition to the existing input and clipping settings, were:

```sh
export TOS_AUDIO_BUFFER_MS=240 TOS_AUDIO_PREFILL_MS=200 TOS_AUDIO_DRIFT_FIX=1
export TOS_AUDIO_STALE_GUARD=1 TOS_DIAG_AI_REPEAT=1
```

Unset TOS_AUDIO_STALE_GUARD to disable suppression; TOS_DIAG_AI_REPEAT alone observes repeated blocks. The original 30 FPS draw cap and independent game-clock lock are unchanged.

## Verification

- Standalone guard: 20,166 checks on host and ARM64 QEMU, including 10,000 bit-identical fresh blocks, confirmed stale bursts, acknowledged identical blocks, diagnostic-only mode, movie refill and different sample rates. Run `c++ -std=c++17 -O2 test-guard.cpp -o test-guard && ./test-guard` in this directory.
- Host ring recovery: synthetic short-read and reserve recovery test passed, including bounded fade and return to bit-identical healthy output. The test includes the patched Starlet audio_output.cpp and requires its headers and host dependencies.
- Disc test: 126 checks across six alternate swaps from each starting disc on ARM64. The test includes the patched DI source and links the production runtime; it requires the player's own two raw disc images. It does not supply any game content.
- Memory-card failure and retry: 12 and 14 checks in two synthetic fault-injection scenarios, including cold reopen, earlier save preservation and no rollback of a newer valid snapshot. The test includes the patched EXI source and links the runtime and card libraries; run with no argument for retry, or with any argument for successful-newer-save coverage.
- Device: a real skit and battle through victory and return to the world completed; 151 confirmed replay blocks suppressed, zero ring underruns or dropped writes on this route. Eight active battle timing windows averaged 99.90% game speed (99.88% minimum); five overlapping renderer measurements averaged 29.64 drawn FPS (28.4 minimum, 30.0 maximum). These are distinct counter samples, not a whole-game minimum. No private records, clips, saves, game data or test binaries are included.

See the root CREDITS.md for upstream attribution. The public export remains source-only research.
