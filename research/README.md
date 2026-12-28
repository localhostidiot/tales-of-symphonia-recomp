# Production optimization research and source inventory

The production build combined the Gekko Recomp fbe643bc136d010e01b71487967d4a8647a6e3fb base, Starlet 9431ae80e003a7dc024b5dde7b424d83f393132a, selected newer FIFO improvements and local exact compatibility changes. The baseline in the root uses earlier pinned dependencies and source diffs. The two production patches preserve the source modifications found in the newer dependency checkout. The production-hooks directory records the hand-written source of later experiments/selected runtime components, organized by responsibility, rather than a single independently buildable CMake target.

Some private build-only input tables (movie packet fingerprints/index maps, original battle roster data, and CAB identities), generated translated DOL/REL images, PGO profiles, game-derived native code, and proprietary media have intentionally not been published. Local generation and integrating the overrides into one portable build are still outstanding. Do not deploy the research launcher directly: its binary/cache directory names and feature switches refer to the tested, locally generated private build, and several pieces require game-specific local analysis. It is included to document settings and the control map, not as an installer.

## Accepted and rejected work

- Original disc switching, card save/reload, 32 kHz original audio and movie-local AI event cadence preserved. The opening and pre-school video paths were repaired; the GameCube movie source cadence is about 29.97 frames per second, not 60.
- Native field/town 30 FPS cadence restored, with skit and battle clock kept separate.
- CI4/CI8 palette invalidation restored colored battle attack portraits and menu icons. Color correctness takes precedence over a small speed gain.
- Restored exact actor collision after Lloyd's close-range strikes were found missing. No actor, particle, hit-detection, or game-update skipping in the accepted player build.
- Exact matrix and signed animation changes, FIFO capacity, audio conversion, shader caching and whole-function layout improved matched portions of late combat. A 30 FPS draw cap is preferable to uncapped rendering on this device: measured 97.41%/29.03 vs 79.21%/47.63 on a matched segment.
- Hardware testing showed CPU-side graphics SDK and game compute overhead, not just pixel fill; reducing resolution or removing shadows did not resolve the heavy combat deficit. Memory clock tuning helped a tested scene; higher GPU clock did not demonstrate material improvement. CPU uses only a stock advertised frequency, with a thermal release threshold in the historical launcher.
- Generic register allocation, native math, display-list cache, FIFO fusion, and other exact compiler trials had mixed or negligible whole-game results; several candidates were rejected. The production goal remains unmet in heavy late-game scenes.

See the root README for selected benchmark averages. Preserve original clock, sound, palette and collision when conducting future experiments. Match encounter composition and battle tick windows, not just wall-time input scripts. Do not use victory-screen FPS as a substitute for battle measurements.

The standalone public baseline is a starting point; this archive records later non-game source for further integration, not a guarantee of the final private build's exact reproducibility.

## December 24 follow-up

[Input and combat audio safeguards](updates/20261224-input-audio/README.md) records the tested follow-up, source patches, synthetic tests, and synthetic clipping verification. This remains an experimental source archive, not the original game.

[Transition recovery, repeated disc switching and memory-card retry](updates/20261224-transition-recovery/README.md) documents the latest validated patches and regression tests.

## December 25 follow-up

[Upstream shader-program sharing evaluation](updates/20261225-starlet-program-sharing/README.md) records the actual GKD control/candidate results and why the existing private release was retained. The experiment is not integrated into the public baseline.

[Upstream Mali render-pass lifetime backport](updates/20261225-starlet-mali-renderpass/README.md) records the adopted source patch, exact source prerequisites, regression tests and matched real-device combat improvement. The public build baseline is still distinct.

## December 27 follow-up

[Verified town-only direct vertex conversion cache](updates/20261227-town-direct-conversion/README.md) records the adopted source patch, prerequisites, tests and real-device town improvements. Combat retains the prior path.

[Battle menu transition rendering guard](updates/20261227-battle-menu-transition/README.md) records the deployed targeted candidate, source patch and hardware menu-test status; the exact intermittent flash still needs confirmation.
