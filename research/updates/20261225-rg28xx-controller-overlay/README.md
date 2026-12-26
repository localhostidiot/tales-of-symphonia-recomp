# RG28XX muOS controller remapping and quit menu

This directory contains **source-only** changes to the MIT-licensed [Producdevity SBC Port Overlay](https://github.com/Producdevity/sbc-port-overlay), based on upstream revision [147129a3d0b4f3266b4a9627571ff6c5575440d8](https://github.com/Producdevity/sbc-port-overlay/commit/147129a3d0b4f3266b4a9627571ff6c5575440d8). Original copyright and license are retained in [LICENSE-SPO](LICENSE-SPO). No executable, game data or ROM download is included.

The changes were prepared for the **Anbernic RG28XX running muOS**; the existing GKD Pixel 2 release and default control configuration were not changed.

## Controller menu

Open **Overlay → Remap Buttons**. Select a GameCube A/B/X/Y/L/R/Z action and press the desired physical face or shoulder button. An already-assigned physical button swaps with the previous assignment, preventing duplicates. Apply saves a per-game overlay configuration; Reset restores defaults in the draft and Cancel discards pending changes.

The **D-pad / Analog** row follows Game Z. Analog is the default (hold L2 temporarily for GameCube digital D-pad); selecting Digital reverses the behavior (hold L2 temporarily for analog movement). The overlay always uses raw direction/navigation inputs and system/exit controls remain reserved. The main Overlay tab also has **Quit Game**, which delivers SDL_QUIT to the existing normal game shutdown path instead of force-killing the process.

## Source application and local build

Check out the exact upstream overlay revision above, then from its root:

    git apply /path/to/spo-button-remap-quit-dpad.patch
    cmake -S . -B build -G Ninja -DSPO_BUILD_TESTS=ON -DSPO_BUILD_PRELOAD=ON
    cmake --build build
    ctest --test-dir build --output-on-failure

Use a target ARM64 compiler/sysroot and SDL2/GLES appropriate for muOS. Do not use host libraries on the target. The patch includes host regression coverage. The additional SDL2 fixture (test-sdl2-preload.c, test-fake-controller.c) is entirely synthetic: build the fake controller as a shared SDL2 test library and the fixture against it and SDL2; select software GLES/offscreen display in the test environment, give SPO_CONFIG a new writable path, and preload the locally built overlay shim followed by the fake controller library. Never install the test-only fake controller library with the game.

## Validation scope

- Earlier RG28XX muOS builds were physically playtested by the owner, who reported mixed controls. The final mapping/quit update and subsequent direction-toggle update were installed and checksum-verified on the RG28XX microSD card; final physical handheld confirmation of these changes is still pending.
- Host overlay suite: all eight tests passed, including 100,000 randomized one-to-one assignment operations, config migration, persistence, resetting, cancelling and quit request handling.
- ARM64 core regression and synthetic SDL2/GLES event/polling fixture passed under QEMU, including physical button capture, R2 mapping, D-pad/L2 mode swap and normal SDL_QUIT delivery.
- 64 combinations of directional input, L2 held/released and mode selection were exercised against both actual title-specific GameCube input conversions. Analog and digital movement were mutually exclusive.
- These are control correctness checks, not a claim of RG28XX frame-rate or full-game compatibility.

Original game assets, game executables, translated game code, ROMs, disc/movie caches and saves are not included. See the project credits for the original recompiler/runtime and handheld tooling.

## Tales native integration

Tales links the overlay statically; apply [starlet-controller-remap.patch](starlet-controller-remap.patch) to Starlet at production revision [9431ae80e003a7dc024b5dde7b424d83f393132a](https://github.com/Producdevity/starlet/commit/9431ae80e003a7dc024b5dde7b424d83f393132a), using the retained [GPL-3.0 license](LICENSE-STARLET). Controller polling supports the overlay permutation and R2 mapping, reads a physical hat for RG28XX analog movement, and preserves raw L2 during overlay capture. Rebuild the target frontend including patched SDL2 adapter and static overlay, then link the RG28XX-specific executable with the original timing/render settings. No second overlay preload is needed. The original GKD build is unchanged. The private Tales candidate completed a 20-second ARM64 QEMU startup and normal exit; the public baseline is not byte-identical to that optimized build. Apply changes to the appropriate local baseline, not original guest data.
