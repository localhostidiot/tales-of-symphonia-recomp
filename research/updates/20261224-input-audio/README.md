# December 24 input and audio safeguards

A controller input issue was investigated in the early Martel Temple scripted encounter. The following changes are general controller and numeric audio safeguards; private gameplay sessions, save information and their measurements are intentionally excluded.
The scoped Pixel 2 safeguard preserves an A-down event for one retrace even if SDL has already processed its corresponding release. It also reconciles stale closed-overlay input capture only when the physical controller and all keyboard keys are neutral. It does not bypass dialogue, skip a cutscene, force game input, or alter game speed.

The optional level correction targets saturation of the 16-bit combat audio output, without changing the nominal audio clock. The optional TOS_AX_CLIP_GUARD setting applies common stereo gain before the AX final output clamp only when an overload requires it, with a four-block smooth release. Voice pitch, sample-rate conversion, sample length, DSP messages and voice state are unchanged. When disabled, the output is bit-identical to the reference on the synthetic cases. This is a clipping mitigation, not a pitch correction.

The standalone tests in this folder are synthetic and contain no game recordings or game code:

- pixel2-edge-test.cpp: SDL2 virtual controller; proves the down-and-up event can be missed by polling current state, and that the one-retrace latch retains the tap.
- clip-guard-test.cpp: compares original upstream AX output to the new peak guard's disabled mode, then verifies enabled peak reduction. Requires compiling the reference upstream ax.cpp with -Dcreate_ax=create_ax_reference and linking the modified AX source and Starlet DSP support.
- voice-transition.cpp: synthetic PCM/ADPCM, sample-rate ratio, loop/end and voice state comparisons of original source versus inline, worker and NEON code. Requires the same renamed upstream reference AX factory.

The game-free comparison was independently repeated at the byte level against the original AX microcode loaded from the developer's own local game, after properly initializing the reference DSP loop analyzer; no original microcode or actual media is included here. 260,640 bytes compared with zero mismatches across the synthetic sample/output test. The limiter's numeric tests showed 960 clipped synthetic samples reduced to zero on both host and ARM64 QEMU.

Use the updated source snapshots and patches in the same newer research build context documented in the parent README. They are not yet integrated into the separately buildable root baseline. Diagnostic TOS_DIAG_PAD and TOS_DIAG_AUDIO are optional developer-only numeric logging switches. The game must still be supplied by the player.

## Installation and validation

The guarded runtime is a GKD Pixel 2 trial. Set TOS_AX_CLIP_GUARD=1 to enable the optional limiter; disable by leaving it unset. The launcher can opt out using TOS_AUDIO_CLIP_PROTECTION=off. The original draw cap, controller map, supported stock clock safeguards and save paths are not changed. This does not claim universal gameplay correctness or correct the pitch of any particular sound.

Game-free validation: the ARM64 SDL system-library virtual-controller test demonstrated that a fast A tap can be missed by state-only polling; a one-field edge retains the tap. The overlay core release/reset regression passed. The numeric overload tests reduced 960 clipped synthetic samples to zero on host and ARM64 QEMU; disabled mode remained bit-identical.

All data in these public tests is generated synthetic test data. No game input trace, private playthrough record, game code, media or save data is included.
