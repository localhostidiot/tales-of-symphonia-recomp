# Tales of Symphonia — ARM64 handheld recompilation research

An unofficial, source-only GameCube port project for Linux ARM64 handhelds, primarily the GKD Pixel 2 running ZyperOS, also tested on the Anbernic RG28XX running muOS. Earlier work targeted the R36S. It uses **Gekko Recomp** and **Starlet** to translate the original PowerPC executable to native ARM64 code and provide its graphics, disc, controller, audio, DSP, and timing interfaces.

**Upstream credits:** [Producdevity / Gekko Recomp](https://github.com/Producdevity/gekko-recomp) and [Starlet](https://github.com/Producdevity/starlet) provide the core recompiler and runtime. Development and handheld testing guidance comes from [SBC Handheld Development Skill](https://github.com/Producdevity/sbc-handheld-development-skill). The controller overlay work builds on [SBC Port Overlay](https://github.com/Producdevity/sbc-port-overlay). See [full credits and research references](CREDITS.md).

**Experimental / not a finished release.** Attempts to maintain a flat 30 FPS while preserving original game timing. Full speed and smooth rendering are not guaranteed in every scene; heavy combat and transitions can still drop frames. The source baseline below is not byte-identical to the private optimized build; separate source and findings are archived under [research](research/README.md).

## Quick start (own disc images)

You only need your own USA revision 0 ISO(s) and an ARM64 Linux development environment. In Ubuntu/Debian (or Ubuntu under WSL2), install the build dependencies below. From a fresh clone of this repository:

    python3 tools/setup_port.py --disc ~/games/disc1.iso --disc2 ~/games/disc2.iso --output ~/tos-port --device gkd-pixel2

Disc 2 is optional if you only want to start the game. On an x86-64 computer, add `--arm64-prefix /path/to/target/development/prefix` after installing an AArch64 cross compiler and SDL2/GLES target development headers and libraries; or use `--toolchain /path/to/toolchain.cmake`. The shipped toolchain expects `include/SDL2`, `include/GLES3` and `lib/aarch64-linux-gnu` under that prefix. Use a sysroot compatible with the handheld, not your PC's libraries. If you have already built **this public baseline**, add `--runtime /path/to/tales-symphonia` to skip building. Add `--check` to validate the files before copying.

Copy the **contents of the new staging directory** `~/tos-port` to your games SD partition root. For ZyperOS the resulting paths are `Roms/Ports/Tales of Symphonia.sh` and `Roms/Ports/tales-symphonia/`. For muOS use `--device rg28xx`: the launcher is under `ROMS/PORTS/` and data under root `ports/tales-symphonia/`. For PaperPlane use `--device rg28xx --layout paperplane` (both under `Roms/PORTS/`). Generic targets use a `Ports/` staging folder; copy its contents to your configured port directory. The launcher resolves the data path relative to itself. Select **Tales of Symphonia** in Ports. First launch builds game code from your own ISO locally. The script checks game ID, revision, disc number, full ISO size and ARM64 ELF header; it refuses existing outputs and never overwrites installed games or saves. The separately documented RG28XX remap research patch is not automatically integrated into this public baseline.

No game files are fetched from the internet. Keep the staged directory private. Full hardware playthrough and automatic swapping on this exact baseline remain unverified.

## What you need

- A personally dumped US GameCube copy of Tales of Symphonia, revision 0 (game ID GQSEAF). Disc 1 is required; Disc 2 is needed for the second half of the game.
- Linux ARM64 with SDL2, OpenGL ES 3.1, CMake, Ninja, a C/C++ compiler and Git. The GKD uses ZyperOS. A cross compiler and matching device sysroot may also be used.
- This repository **contains no game ROMs, DOLs, RELs, translated code, copyrighted music, fonts, images, game movie files, saves, or binaries**. These are deliberately not distributed. Translation occurs locally using the player's own disc.

## Build the public baseline

On an ARM64 Linux development system with the SDL2/GLES development packages installed:

    # Debian/Ubuntu example for a development computer; not the handheld firmware.
    sudo apt install git cmake ninja-build build-essential python3 libsdl2-dev libgles2-mesa-dev
    python3 tools/prepare.py
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target tales-symphonia -j4
    mkdir -p local
    # Copy your own raw ISO files into local/disc1.iso and local/disc2.iso.
    ./run.sh

The source dependencies are pinned in [dependencies.json](dependencies.json); the prepare script fetches upstream code, applies the earlier port's two source patches and copies its additional headers. It never downloads discs. The launch script checks the disc header and retains saves and translation caches outside the repository. The original game clock is locked independently of a maximum 30 rendered frames per second. Use an appropriate SDL2/GLES display/audio setup. For cross-compilation, pass -DCMAKE_TOOLCHAIN_FILE=/path/to/toolchain.cmake and point CMake's SDL2 and GLES include/library options at the target sysroot; do not use host libraries.

For a GKD Ports package, place the locally built runtime, config and launcher in a game directory in Ports. Supply your own local discs, keep the save and cache directories writable, and use a single launch entry. The research launcher documents the tested GKD controller map and stock clock/thermal safeguards. It is not a ready-to-deploy public release.

## Performance and supported handhelds

Attempts to maintain a flat **30 FPS**. The original game clock and the number of rendered frames are separate, and heavy scenes can run below the target. Both discs and automatic switching, saving and reloading, controller input, original hit detection, graphics and movie timing have been tested on the private GKD Pixel 2 build. Detailed measurements, caveats and historical experiments are available in the [research notes](research/README.md).

The port has also been playtested on an **Anbernic RG28XX running muOS**. A device-specific controller overlay adds individual A/B/X/Y/L/R/Z remapping, persistent D-pad/analog selection with L2 as the alternate mode, and a clean Quit Game action. The final update was installed on the RG28XX card and validated with host/ARM64 tests; its final physical control behavior awaits the owner's confirmation. No RG28XX performance numbers are claimed. See [RG28XX controller overlay source and validation](research/updates/20261225-rg28xx-controller-overlay/README.md). The established GKD configuration is unchanged.

## Credits and licenses

The core technology is the work of Producdevity and the upstream Gekko Recomp/Starlet contributors. See [CREDITS.md](CREDITS.md) for the dependency and research attribution, including the upstream pull requests and issue. Port code and modifications are GPL-3.0, except separately marked components whose original terms are retained. The original game and assets are owned by their respective rights holders; this independent project is not affiliated with Namco, Bandai Namco or Nintendo.

## Source export validation

The pinned baseline patches applied cleanly, and the source-only baseline cross-compiled and linked successfully as an AArch64 ELF with GCC 13 using the local SDL2/GLES target sysroot (126 build steps). The disc header checker passed synthetic valid and invalid header tests. The exported baseline has not been run on a handheld, and the separate research overrides are not yet integrated into this baseline.

Latest follow-ups: [December 24 input and audio safeguard research](research/updates/20261224-input-audio/README.md) and [transition audio recovery, repeated disc switching and memory-card retry](research/updates/20261224-transition-recovery/README.md), for the GKD Pixel 2. Original sample rate and game timing are retained. No game content is shipped.
