# December 27: Town-only direct vertex conversion cache

**Decision: promoted on GKD Pixel 2.** The memo reuses byte-identical converted geometry only inside positively identified town draw scopes. Index-based, matrix-latched, merged and uncertain draws use the original renderer. The existing ordered town marker expires at the first display copy/end or superseding/invalid marker; the scoped thread-local flag restores on return. No geometry, lighting, textures, audio, game clock, gameplay, controls or saves are deliberately changed. Combat follows the original rendering path.

## Validation

Matched Flanoir town tests on actual GKD Pixel 2, with the same stock-supported clocks, full game clock, same route and 30 FPS cap. Unique presented FPS and long-frame percentage (over 50 ms):

| Direction | Prior FPS | New FPS | Prior long frames | New long frames |
|---|---:|---:|---:|---:|
| Forward | 22.10 | 29.38 | 26.73% | 0.151% |
| Reverse order | 22.64 | 29.65 | 21.93% | 0.150% |

Original game clock remained nominal (~59.9 fields/s). Static scene geometry, text and colors visually matched. Original battle path was verified in a real formation 722 battle: memo calls, eligibility and hit counters stayed zero. Mixed formation 725 comparisons had similar performance; we do not claim a combat FPS gain. These results are representative matched town routes, not whole-game performance guarantees.

The synthetic regression suite completed 15,840 exact draw conversions; ordered marker tests passed ten actual draw callbacks across town begin/end, copy, generic supersession, invalid marker and TLS restoration. On-device proof comparisons were exact for hundreds of thousands of converted records within matched intervals. The release launcher uses only the town-scoped opt-in (TOS_QA_DIRECT_MEMO=1), not the expensive verification mode.

## Source

- **town-only-direct-conversion.patch**: exact source adaptation against the private optimized e88 renderer and town-native30 GX translator.
- **reference-base/**: corresponding two exact open-source prerequisite files. From a scratch copy of this directory run `git apply --check /path/to/town-only-direct-conversion.patch`. This is not a standalone runtime.
- **test-town-scope.cpp**, **renderer-town-gate-tests.cpp**: source tests using the existing runtime and upstream Starlet fixture harness, not standalone executables.
- **SOURCE-SHA256.txt**: source file identities.

Private deployed runtime checksum: 43caae0d43c1d8dec49d1996b8a11e180338e23abc688874306d95e78be689cf; previous exact installed e88 baseline 8f83e56d10cd3c5f79b188f46ca3946ed454074264bf5e098d61c261a3bfe149. The separate public baseline does not reproduce the private executable by itself: local analysis and PGO inputs are not included. No game assets, generated game code, binary, personal saves or screenshots are distributed.

Credit to Producdevity's [Starlet](https://github.com/Producdevity/starlet), [Gekko Recomp](https://github.com/Producdevity/gekko-recomp), and [SBC handheld development reference](https://github.com/Producdevity/sbc-handheld-development-skill), and their upstream contributors. See [repository credits](../../../CREDITS.md).
