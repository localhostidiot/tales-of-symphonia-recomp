# Tales of Symphonia — ARM64 handheld recompilation research

An unofficial, source-only GameCube port project for Linux ARM64 handhelds, primarily the GKD Pixel 2 running ZyperOS. Earlier work targeted the R36S. It uses **Gekko Recomp** and **Starlet** to translate the original PowerPC executable to native ARM64 code and provide its graphics, disc, controller, audio, DSP, and timing interfaces.

**Experimental / not a finished release.** The best tested private performance build runs many areas at or near full speed, but heavy four-enemy battles and late-game spells still miss the performance target. The source baseline below is not byte-identical to that private optimized build; the later optimization source and findings are provided separately under [research](research/README.md). No hardware test was performed for this source export.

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

## December 25 hardware follow-up

The existing optimized private GKD build (strict audio and palette-safe graphics) remains installed. Recent testing compared the [Gekko FIFO and draw-done update](https://github.com/Producdevity/gekko-recomp/commit/6e81142569a530707de38079bfac38932438d4fc) using the same late-game encounter, arena, enemy composition, and combat update interval (observed ticks 60–360):

| Runtime | Actual game-clock speed in matched interval |
|---|---:|
| Original control, first/cold test | 89.17% |
| Corrected full-update candidate | 87.66% |
| FIFO-only candidate | 93.11% |
| Retained original control, warmed repeat | **94.94%** |

No unique-FPS measurement was synchronized to this short matched combat interval, so these percentages should not be paired with town or unrelated battle FPS values. Warmed cache effects explain the initial apparent FIFO gain. The candidate builds completed the mixed route and the corrected full candidate passed the upstream graphics regression, but neither produced a reliable speed improvement; the existing installed runtime remains unchanged. During steady snowfield movement both the original and candidate generally rendered around 30 unique FPS; transitions and heavier scenes are excluded from that statement.

**December 25 shader-sharing follow-up:** synchronized actual snowy field battles on the retained private runtime (formations 725 and 723) passed 4/4 sampled simultaneous minimum windows, averaging approximately 100% game clock and 29.80 unique swaps/s. These are two lighter encounters, not a retest of dense late-game combat. The newer upstream Starlet shader-sharing candidate was **not installed**: one matched light encounter averaged 100.0% / 29.80 unique FPS on the control versus approximately 98.4% / 29.32 on the candidate; the candidate missed the 97% speed floor in one matched window. Some loading hitches were shorter in mixed runs, but different encounter timing prevents attributing that reliably to the shader change. See [the measured shader-sharing evaluation](research/updates/20261225-starlet-program-sharing/README.md) for limitations and exact tick comparisons.

The historical scenario measurements below remain valid for their measured private-build intervals, not promises about all gameplay or the separately buildable public baseline. The new tests are follow-up research only; the public dependency pins and build instructions are unchanged.

## Tested performance of the optimized private build (not this baseline)

The goal is **97% original-speed game clock and at least 27 unique rendered FPS simultaneously**, ideally 100% and 30 FPS. Selected measured active intervals on GKD Pixel 2:

| Scenario | Game clock | Unique FPS |
|---|---:|---:|
| Disc 2 matched battle segments | 98.72% | 29.08 |
| Vidarr and guards | 100.01% | 28.72 |
| Dense sewer combat | 91.42% | 27.44 |
| Gatekeeper boss | 94.48% | 26.53 |
| Ice Temple battle | 89.71% | 26.87 |
| Dense snowy overworld | 78.87% | 23.61 |
| Mithos matched late boss | 83.87% | 25.21 |

These are averages of measured windows, not universal minimums. Flanoir town averaged 29.62 unique FPS (19/19 sampled field windows at least 27), and the Good Doctor skit rendered 30 FPS. Both discs and automatic switching, saving/reloading, valid controller mapping, palette correctness, original hit detection, and movie cadence were accepted on the private build. For details and caveats, see [research notes](research/README.md).

## Credits and licenses

The core technology is the work of Producdevity and the upstream Gekko Recomp/Starlet contributors. See [CREDITS.md](CREDITS.md) for the dependency and research attribution, including the upstream pull requests and issue. Port code and modifications are GPL-3.0, except separately marked components whose original terms are retained. The original game and assets are owned by their respective rights holders; this independent project is not affiliated with Namco, Bandai Namco or Nintendo.

## Source export validation

The pinned baseline patches applied cleanly, and the source-only baseline cross-compiled and linked successfully as an AArch64 ELF with GCC 13 using the local SDL2/GLES target sysroot (126 build steps). The disc header checker passed synthetic valid and invalid header tests. The exported baseline has not been run on a handheld, and the separate research overrides are not yet integrated into this baseline.

Latest follow-up: [December 24 input and audio safeguard research](research/updates/20261224-input-audio/README.md), for the GKD Pixel 2, with original sample-rate and timing behavior retained. No game content is shipped.
