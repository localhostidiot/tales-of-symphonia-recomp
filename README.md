# Tales of Symphonia — ARM64 handheld recompilation research

An unofficial, source-only GameCube port project for Linux ARM64 handhelds, primarily the GKD Pixel 2 running ZyperOS, also tested on the Anbernic RG28XX running muOS. Earlier work targeted the R36S. It uses **Gekko Recomp** and **Starlet** to translate the original PowerPC executable to native ARM64 code and provide its graphics, disc, controller, audio, DSP, and timing interfaces.

**Upstream credits:** [Producdevity / Gekko Recomp](https://github.com/Producdevity/gekko-recomp) and [Starlet](https://github.com/Producdevity/starlet) provide the core recompiler and runtime. Development and handheld testing guidance comes from [SBC Handheld Development Skill](https://github.com/Producdevity/sbc-handheld-development-skill). The controller overlay work builds on [SBC Port Overlay](https://github.com/Producdevity/sbc-port-overlay). See [full credits and research references](CREDITS.md).

**Experimental / not a finished release.** Attempts to maintain a flat 30 FPS while preserving original game timing. Full speed and smooth rendering are not guaranteed in every scene; heavy combat and transitions can still drop frames. This public, self-translating build does not need any private game-derived cache or profile. Separate experiments and historical private build findings are archived under [research](research/README.md); these are not represented as reproduced optimizations.

## Quick start (own disc images)

You only need your own USA revision 0 ISO(s) and an ARM64 Linux development environment. In Ubuntu/Debian (or Ubuntu under WSL2), install the build dependencies below. From a fresh clone of this repository:

    python3 tools/setup_port.py --disc ~/games/disc1.iso --disc2 ~/games/disc2.iso --output ~/tos-port --device gkd-pixel2

Disc 2 is optional if you only want to start the game. On an x86-64 computer, add `--arm64-prefix /path/to/target/development/prefix` after installing an AArch64 cross compiler and SDL2/GLES target development headers and libraries; or use `--toolchain /path/to/toolchain.cmake`. See the verified Ubuntu cross-build configuration below. The shipped toolchain expects `include/SDL2`, `include/GLES3` and `lib/aarch64-linux-gnu` under that prefix. Use a sysroot compatible with the handheld, not your PC's libraries. If you have already built **this public baseline**, add `--runtime /path/to/tales-symphonia` to skip building. Add `--check` to validate the files before copying.

Copy the **contents of the new staging directory** `~/tos-port` to your games SD partition root. For ZyperOS the resulting paths are `Roms/Ports/Tales of Symphonia.sh` and `Roms/Ports/tales-symphonia/`. For muOS use `--device rg28xx`: the launcher is under `ROMS/PORTS/` and data under root `ports/tales-symphonia/`. For PaperPlane use `--device rg28xx --layout paperplane` (both under `Roms/PORTS/`). Generic targets use a `Ports/` staging folder; copy its contents to your configured port directory. The launcher resolves the data path relative to itself. Select **Tales of Symphonia** in Ports. First launch builds game code from your own ISO locally. The script checks game ID, revision, disc number, full ISO size and ARM64 ELF header; it refuses existing outputs and never overwrites installed games or saves. The RG28XX launcher selects the included controller profile and the remap/quit overlay; the GKD launcher retains its established default mapping.

No game files are fetched from the internet. Keep the staged directory private. A complete hardware playthrough and all disc transitions have not yet been verified on this public build. The tested Disc 1-to-Disc 2 virtual cover cycle worked when loading a late-game practice save.

## Optional ZyperOS save states (experimental, off by default)

The normal build and install above use ordinary in-game memory-card saves. No save-state code or firmware setting is enabled by default. ZyperOS 1.1.3 release-candidate port checkpoints are full running-process snapshots, not GameCube memory-card saves. Stock firmware only accepts its own listed ports (Tile World); this repository cannot add compatibility or change your OS automatically.

If you want to try the optional, separately compiled checkpoint-safe variant on a GKD Pixel 2 with compatible ZyperOS state support, stage it in a **new folder**:

    python3 tools/setup_port.py --disc ~/games/disc1.iso --disc2 ~/games/disc2.iso --output ~/tos-port-state --device gkd-pixel2 --arm64-prefix /usr --zyperos-save-states

On native ARM64 Linux omit the cross-compiler prefix. The manual CMake equivalent is a separate build directory with `-DTOS_ZYPEROS_STATE=ON`.

1. Back up the installed port's ordinary `saves/` memory-card files and any existing launcher before installing. Do not delete the memory-card files. Keep the normal installation as your rollback.
2. On your games SD partition, locate `ZyperOS/portstates.txt` beside the firmware launcher `launch.sh`, and manually add this exact filename on its own line: `Tales of Symphonia.sh`. Keep the existing entries. Do not add it for the normal build. Nothing here edits firmware, this list, or your existing saves.
3. Start the new build from the beginning (not from an old process checkpoint). Test a new checkpoint in a safe scene, its immediate resume, a complete quit-save and cold load, then real battles before relying on it. The in-game memory-card saves still work independently.
4. To return to the normal build, remove only the Tales filename from the firmware list and restore the backed-up normal runtime. Existing checkpoints are build/firmware-specific; do not use stale checkpoints to launch replacement binaries. Preserve the ordinary memory-card files.

This source backport uses the documented ZyperOS SDL state participant ABI, a strictly synchronous rendering resource boundary, guest clock rebase and checkpoint-only allocator trimming on glibc. It dynamically discovers the firmware API instead of packaging firmware or SDL binaries. Without state-request FDs the variant uses normal gameplay settings. The prior private GKD build's checkpoint/rumble and power-off fix was verified independently; this separately rebuilt public variant has not yet had physical CRIU/power/rumble and performance testing. The stock RC1 portkeys rumble-erasure wait defect can stall checkpoint handoff. Use firmware that has that fix or avoid the optional feature; no unsupported system patch is installed by this project. Do not force power off while writing. No RG28XX checkpoint compatibility or save/load speed is promised.

The January 1 checkpoint correction avoids an observed Panfrost compute-fence failure after a restored GL context by using the existing synchronous framebuffer readback for resident RGBA8 texture copies only after successful checkpoint takeback. Ordinary builds and cold-start rendering retain the original path. This is a targeted crash safeguard, not a graphics quality reduction or a performance claim. The equivalent change was exercised on actual GKD hardware in a separate private build; see [verification](VERIFICATION.md#checkpoint-resident-texture-readback). Preserve existing process checkpoints with their compatible old executable, then start the replacement build from an ordinary in-game save.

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

The source dependencies are pinned in [dependencies.json](dependencies.json); the prepare script fetches upstream code, applies the three source patches and copies the additional headers. It verifies the Gekko, Starlet, SBC overlay and zstd revisions, and records the exact patched state and header hashes so subsequent builds reject unexpected modifications. Cross-build folders are isolated by the toolchain and target prefix. It never downloads discs. The launch script checks the disc header and retains saves and translation caches outside the repository. The original game clock is kept separate from rendering. The launcher uses the original draw cadence rather than an extra frame-skipping limit. Use an appropriate SDL2/GLES display/audio setup. For cross-compilation, pass -DCMAKE_TOOLCHAIN_FILE=/path/to/toolchain.cmake and point CMake's SDL2 and GLES include/library options at the target sysroot; do not use host libraries.

### Verified x86-64 Ubuntu 24.04 cross-build

With Ubuntu's arm64 package architecture enabled and its ARM package sources configured, install `g++-aarch64-linux-gnu gcc-aarch64-linux-gnu libsdl2-dev:arm64 libgles-dev:arm64 libegl-dev:arm64`, plus the standard Git/CMake/Ninja/Python build tools above. With those packages installed under `/usr`, the single command is:

    python3 tools/setup_port.py --disc ~/games/disc1.iso --disc2 ~/games/disc2.iso --output ~/tos-port --device gkd-pixel2 --arm64-prefix /usr

This was built with GCC 13.3, CMake 3.28.3, Ninja 1.11.1, SDL2 2.30.0 development libraries and GLVND 1.7.0 on Ubuntu 24.04. The target uses its own system SDL2/GLES libraries at runtime. For an alternative SDK, use the matching target sysroot/toolchain. Do not copy host libraries to the device.

The source patches include the GKD face-label mapping (A/B/X/Y), L/R on L1/R1 respectively, Z on R2, D-pad as analog movement normally and digital D-pad while holding L2. The short-A latch retains one real tap at the next retrace; it does not trigger dialogue itself. The generic and RG28XX mappings remain separate. Select the appropriate device flag. The runtime passes genuine GameCube motor start and stop commands to SDL on compatible motors; physical motor events in this exact Tales build have not been confirmed.

## Performance and supported handhelds

Targets **30 FPS** using the game's native drawing cadence rather than an extra frame-skipping cap. The original game clock and the number of rendered frames are separate, and heavy scenes can run below the target. Historical tests of both discs, automatic switching, saving and reloading, controller input, original hit detection, graphics and movie timing were performed on a separate local optimized GKD Pixel 2 build. They should not be interpreted as full-playthrough validation of the public build. Detailed measurements, caveats and historical experiments are available in the [research notes](research/README.md).

The port has also been playtested on an **Anbernic RG28XX running muOS**. A device-specific controller overlay adds individual A/B/X/Y/L/R/Z remapping, persistent D-pad/analog selection with L2 as the alternate mode, and a clean Quit Game action. Earlier private port builds were tested on the RG28XX and updated on its SD card. This public integration passes synthetic ARM64 overlay tests; exact public build physical control behavior has not yet been tested on RG28XX. No RG28XX performance numbers are claimed. See [RG28XX controller overlay source and validation](research/updates/20261225-rg28xx-controller-overlay/README.md). The established GKD configuration is unchanged.

The January 2 source update backports Starlet's official block-wise CMPR decoder and larger GL name pool, retaining the existing geometry table and checkpoint readback guard. See [verification](VERIFICATION.md#january-2-official-starlet-texture-and-name-pool-backports) for the separately measured private RG28XX results, startup tradeoff, and limits of this portable source build.

## Credits and licenses

The core technology is the work of Producdevity and the upstream Gekko Recomp/Starlet contributors. See [CREDITS.md](CREDITS.md) for the dependency and research attribution, including the upstream pull requests and issue. Port code and modifications are GPL-3.0, except separately marked components whose original terms are retained. The original game and assets are owned by their respective rights holders; this independent project is not affiliated with Namco, Bandai Namco or Nintendo.

## Source export validation

The baseline was rebuilt from a fresh GitHub clone, with all four pinned dependencies freshly fetched and the player's original discs supplied locally. The ARM64 executable linked from 126 build steps and the unmodified public setup script staged both raw ISO headers successfully. On the physical GKD Pixel 2, the baseline cold-translated 3,611 discovered functions into a new private cache, rendered the title/new-game options/intro and exited normally after a bounded 100-second test. Blank option labels were observed during this run, so this was not a completed graphics or gameplay validation.

The public source correction backports indexed texture palette checking and exact 24×24 CI4 glyph-source mutation validation to both direct renderer paths. It also declares 22 verified original function intervals and their 301 internal switch targets: these are translation-boundary hints, not instructions to skip gameplay. This repaired an indirect-branch failure encountered while loading a late-game field. Translation-cache identity includes the configuration contents and exact-mode policy so older caches will not mask a correction.

Two independent fresh dependency fetches and clean ARM64 builds produced byte-identical binaries under the same documented toolchain. On a GKD Pixel 2, the corrected public source cold-translated 3,576 functions from the player's own disc, displayed the previously missing menu option labels, loaded a late-game practice save, traversed the snowy world map, completed an actual multi-enemy battle including effects and victory, and returned to the map. The public launcher uses the original drawing cadence because the generic draw limiter unnecessarily halves native-30 scenes. The cold late-game test also verified the automatic Disc 1-to-Disc 2 virtual cover cycle and the guest reading Disc 2's ID. Full campaign, all disc transitions, and every save/scene remain unverified.

Historical physical validation above concerns the prior independently reproduced public baseline. The latest source update additionally backports upstream GX display-list lifetime and pending-gather fixes, the host motor interface, the controller overlay, and the generic Mali render-pass lifetime optimization. The December 29 source revision passes the synthetic ARM64 regression and local-owned-disc cold-boot tests; no new handheld speed claim is made. The new general collision-safe geometry-table backport leaves identical vertices and original indices equivalent, without changing resolution or quality. It can be disabled with TOS_GEOMETRY_TABLE=0. See [reproducibility verification](VERIFICATION.md) for the exact build and test commands, toolchain, and limitations. This demonstrates a clean source-to-local-install path, not parity with the separate private optimized builds. For further work see [December 24 input and audio safeguards](research/updates/20261224-input-audio/README.md), [transition recovery research](research/updates/20261224-transition-recovery/README.md), and [research history](research/README.md).
