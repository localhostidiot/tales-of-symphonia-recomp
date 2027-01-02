# Credits, dependencies and references

Thank you to everyone building open GameCube and handheld tooling. This is an independent unofficial port, not an original implementation of the game or a new recompiler project.

## Core technology and direct dependencies

- **[Producdevity / Gekko Recomp](https://github.com/Producdevity/gekko-recomp)** (also originally linked as [gc-recomp](https://github.com/Producdevity/gc-recomp)): original static recompiler, ARM64 backend, guest runtime, device interfaces and SDL/GLES frontend. GPL-3.0. The upstream also credits [kirklandsig/h700-ports](https://github.com/kirklandsig/h700-ports) for parts of the AArch64 translator and memory layout, the PowerPC/750CL architecture documentation, YAGCD, Dolphin SDK interface documentation and GameCube decompilation projects including [doldecomp/sms](https://github.com/doldecomp/sms) and [Moddimation/Yasiki](https://github.com/Moddimation/Yasiki).
- **[Producdevity / Starlet](https://github.com/Producdevity/starlet)**: GX / GLES renderer, disc and card implementations, DSP/audio, controller and host support. GPL-3.0.
- **[Producdevity / SBC Handheld Development Skill](https://github.com/Producdevity/sbc-handheld-development-skill)**: native handheld build, packaging, testing and deployment guidance.
- **[Producdevity / SBC Port Overlay](https://github.com/Producdevity/sbc-port-overlay)**: settings and performance display support (MIT; [RG28XX remapping and quit changes](research/updates/20261225-rg28xx-controller-overlay/README.md) retain the upstream license).
- **[TarikBC / ZyperOS](https://github.com/tarikbc/ZyperOS)**, **[PortMaster](https://github.com/PortsMaster/PortMaster-New)**, [Buildroot](https://buildroot.org/), [Linux](https://kernel.org/), [Mesa / Panfrost](https://docs.mesa3d.org/drivers/panfrost.html), [muOS](https://muos.dev/) (RG28XX target), and [Khronos OpenGL ES](https://www.khronos.org/opengles/): target handheld OS, port ecosystem, toolchain, graphics stack and interface.
- [SDL2](https://github.com/libsdl-org/SDL): SDL2 input/audio/window services; zlib license. [ALSA](https://www.alsa-project.org/) host audio backend.
- [Zstandard](https://github.com/facebook/zstd): compressed disc support via Starlet; upstream dual BSD/GPL terms.
- [fmt](https://github.com/fmtlib/fmt): formatting support (MIT).
- [Dolphin Emulator](https://github.com/dolphin-emu/dolphin): DSP low-level replay/reference and RVZ format documentation; individual license notices apply. This project does not run the entire game in Dolphin.
- [Tilka / HVQM4](https://github.com/Tilka/hvqm4) and hcs/flacs: publicly licensed HVQM4 video decoder research and original H4M audio decoder work; LGPL-2.0-or-later. See [decoder notice](research/production-hooks/movie/NOTICE.md).
- [GCC](https://gcc.gnu.org/), [CMake](https://cmake.org/), [Ninja](https://ninja-build.org/), [QEMU](https://www.qemu.org/), [LLVM](https://llvm.org/) and [Python](https://www.python.org/): compilation, profiling, differential verification and build tooling.

Dependency revisions are recorded in [dependencies.json](dependencies.json). Their licenses and copyright notices remain with the upstream repositories; this source export does not relicense those projects.

## Game-specific and comparative research references

The following resources helped inspect formats, runtime behavior or alternative compiler architectures. They are **references**, not claims their code is integrated in the public baseline.

- [To-Recomp/tos-recomp](https://github.com/To-Recomp/tos-recomp) and [To-Recomp/gcrecomp](https://github.com/To-Recomp/gcrecomp): prior Tales recompilation and GameCube tooling reference.
- [vs-sr-dev/gc-talesofsymphonia-doc](https://github.com/vs-sr-dev/gc-talesofsymphonia-doc): structural documentation and asset/archive compression research.
- [GameCube/Wii Decompilation (doldecomp)](https://github.com/doldecomp), [encounter/decomp-toolkit](https://github.com/encounter/decomp-toolkit), [sp00nznet/gcrecomp](https://github.com/sp00nznet/gcrecomp), [ExpansionPak/DolRecomp](https://github.com/ExpansionPak/DolRecomp), [ethannicholas/gcn-recomp](https://github.com/ethannicholas/gcn-recomp): executable, relocation, analysis and alternative backend research.
- [rowanG077/Resonance](https://github.com/rowanG077/Resonance): battle state/encounter structure reference used for matched test methodology.
- [MolotovMan1263/competingworlds-recomp](https://github.com/MolotovMan1263/competingworlds-recomp): comparative research.
- [Tales of Symphonia speedrun guides](https://www.speedrun.com/tos/guides/xhyge): progression and test-route reference.
- [Custom Robo port work](https://github.com/localhostidiot/custo-robot): earlier related handheld controller/packaging and optimization experiments.
- Original GameCube game: developed by Namco Tales Studio and published by Namco; associated rights and trademarks belong to their respective holders (including Bandai Namco Entertainment and Nintendo). No game content is distributed.

## Optional firmware checkpoint integration

The optional port-side state hook follows the ZyperOS state-participant and SDL2 integration by [TarikBC / ZyperOS](https://github.com/tarikbc/ZyperOS). Its original firmware and SDL source/license remain upstream; no firmware code or proprietary asset is bundled. The optional port-side Gekko/Starlet changes and collision-safe geometry table are GPL-3.0, like their parent runtime.

## Shared upstream work

- [Starlet PR #11 / d27b43e: block-wise CMPR texture decoding](https://github.com/Producdevity/starlet/pull/11) and [PR #15 / 8c6fc34: scene-change GL name pool](https://github.com/Producdevity/starlet/pull/15), adapted to this pinned renderer. PR #11's synthetic partial-block regression is included. Runtime and regression source retain upstream GPL-3.0 terms.

- [Gekko Recomp PR #2: GCC portability](https://github.com/Producdevity/gekko-recomp/pull/2)
- [Starlet PR #3: GLES vertex-material handling](https://github.com/Producdevity/starlet/pull/3)
- [Starlet PR #4: ARM64 AX audio mixing](https://github.com/Producdevity/starlet/pull/4)
- [Starlet commit `3bf51cb`: shader-program sharing](https://github.com/Producdevity/starlet/commit/3bf51cb1776020136d50014ae1d70c6042f28f22) (evaluated December 25; not promoted in this private Tales build).
- [Starlet commit `e88b8a2`: Mali render-pass lifetime and snapshot optimization](https://github.com/Producdevity/starlet/commit/e88b8a2572605581f276832807271dae6f62f925) (adapted, validated and installed December 25).
- [Gekko FIFO and draw-done update](https://github.com/Producdevity/gekko-recomp/commit/6e81142569a530707de38079bfac38932438d4fc) (earlier December 25 hardware comparison; no reliable increase).
- [Gekko Recomp draw-done lifetime fix a5e6c93](https://github.com/Producdevity/gekko-recomp/commit/a5e6c9371547cbed63be7980ea4e33d39db2feb7) and [PR #4 / v0.5.1 pending-gather fix 06584e4](https://github.com/Producdevity/gekko-recomp/commit/06584e451669f02ed22f8704247ac4fb86cf6487), adapted to the older pinned public runtime. Synthetic regression sources retain Gekko GPL-3.0 terms.
- [Gekko Recomp SI motor sink](https://github.com/Producdevity/gekko-recomp/commit/050000e95014675518f5570b20113e6e711726bb), [Gekko frontend wiring](https://github.com/Producdevity/gekko-recomp/commit/da03e3e7236e73fb755955342324fd7c356c8a59) and [Starlet SDL motor update](https://github.com/Producdevity/starlet/commit/857ffd7bcdecd2a16b20510c26517d2cca9243db), with source code under GPL-3.0.
- [Gekko Recomp issue #1: graphics-memory lifetime reproducer](https://github.com/Producdevity/gekko-recomp/issues/1)

Port integration and testing: localhostidiot, with OpenAI Codex assistance. No endorsement or affiliation is implied.
