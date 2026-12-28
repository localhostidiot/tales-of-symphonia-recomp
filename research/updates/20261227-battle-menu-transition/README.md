# December 27: Battle menu transition rendering guard

**Status: targeted candidate deployed on GKD Pixel 2; the original intermittent flash still needs user confirmation.** When backing out of Tech or Item in combat, an older screen can briefly flash before the current scene returns. The 30 FPS draw-admission path can skip a frame that writes a screen texture. If a later draw samples that texture, its previous render can survive.

The patch positively fingerprints the USA revision's battle frame entry, call sites and state accesses. It places an ordered GX marker for battle menu states 7 and 8, and protects the first two normal-combat frames after leaving those states. The renderer admits the actual draw/copy work while that marker is active. No extra game updates, altered inputs, timing cheats, synthetic screens, global resolution reduction, or audio changes are introduced; normal steady battle draw admission and the existing town optimization remain unchanged. The marker expires on display copy or the matched end. The launcher enables `TOS_QA_MENU_FORCE=1`; the detailed opt-in `TOS_QA_MENU_PROBE` is disabled in ordinary launches.

## Validation

- On the original hardware diagnostic, 63 live full-screen RGBA8 texture dependencies were observed after a skipped producer; the prior accepted copy in those observations was two raw copies old. This identifies a real stale-copy risk, **not** a confirmed explanation for the exact reported flash.
- Real GKD battle testing reached the Tech category, repeatedly entered/exited submenu state 8, and visually confirmed the Items submenu, the return to the battle menu and subsequent live combat. The guarded candidate logged 360 protected display copies; test exited normally. The saved frames were periodic, not every frame, so a single-frame intermittent visual defect cannot be ruled out.
- The optional diagnostic bookkeeping test passed on host and ARM64, covering stale producer, fresh overwrite, address reuse, de-duplication and log limits. No claim is made of a steady-combat FPS improvement or exactly 30 FPS in temporarily protected menu states.
- The preceding local release, including the audio cadence recovery and town-only geometry guard, is preserved for rollback. Private deployed candidate SHA-256: `9ed72e5e1699d62b139a6db9738035f4f1d80be02c3b95f8ad541a57c032a959`.

## Source

- [battle-menu-transition.patch](battle-menu-transition.patch): source delta against the relevant private optimized GX and module sources.
- [reference-base](reference-base): corresponding source prerequisites (normalized LF, compiler-local #line stripped); from this directory run `git apply --check ../battle-menu-transition.patch` before applying. This is not a standalone runtime or an automatically integrated root build.
- [SOURCE-SHA256.txt](SOURCE-SHA256.txt): normalized reference and patched-source identities.

Credit to Producdevity's [Gekko Recomp](https://github.com/Producdevity/gekko-recomp), [Starlet](https://github.com/Producdevity/starlet), [SBC handheld development skill](https://github.com/Producdevity/sbc-handheld-development-skill) and the upstream contributors. See [full credits and licenses](../../../CREDITS.md). AI-assisted analysis and implementation. No game files, generated translated code, binaries, personal saves, screenshots or private logs are distributed.
