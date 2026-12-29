# Public source reconstruction verification

This is a clean, self-translating ARM64 port from publicly pinned source and the player's local USA revision 0 GameCube discs (GQSEAF). No translated DOL/REL data, game assets, personal saves, shader caches, or private performance profile is required or distributed.

## Reproduction

On Ubuntu 24.04 x86-64 with the ARM64 development packages and cross-toolchain described in the README:

    python3 tools/setup_port.py --disc ~/games/disc1.iso --disc2 ~/games/disc2.iso --output ~/tos-port-gkd --device gkd-pixel2 --arm64-prefix /usr --jobs 4
    python3 tools/prepare.py --verify

The package contains the compiled native runtime, the text config and a generated shell launcher; the game images in the private staged folder come only from the user's supplied files. Keep the staged directory private. Copy its contents to the games SD partition. Fresh installed data starts without a translated-code cache and without a shared save directory.

Two independent fresh source checkouts at the same source revision and toolchain each fetched and verified these exact dependencies:

- [Gekko Recomp](https://github.com/Producdevity/gekko-recomp): `d9e63cca2619129923ce924ae2c09bbf01cb3bf2`
- [Starlet](https://github.com/Producdevity/starlet): `417a87a0c5a88b965336909499f6adc8f0f5bf78`
- [SBC Port Overlay](https://github.com/Producdevity/sbc-port-overlay): `147129a3d0b4f3266b4a9627571ff6c5575440d8`
- [zstd](https://github.com/facebook/zstd): `794ea1b0afca0f020f4e57b6732332231fb23c70`

Both ARM64 builds linked all 126 steps with GCC 13.3.0, CMake 3.28.3, Ninja 1.11.1, SDL2 2.30.0 ARM64 development package and GLVND 1.7.0. Their executable bytes matched (SHA-256 `0addd3a58db0a100121e3530e28d29149d9c6f009c36b378bf5c85c0aabcb001`). The ELF is not published. Different compiler/SDK versions may produce different executable bytes.

The preparation lock recorded the exact local patches and extra headers. The verifier rejected a deliberate extra-header mutation and accepted the restored exact source. The generated executable's cache test cold-translated 3,576 functions, then correctly reused the unchanged config's cache, and generated a fresh translation after a synthetic config-comment edit; all three runs exited normally. REL module-cache behavior remains unchanged.

## Runtime correctness

The initial clean public port cold-booted, but an option-label rendering problem and an indirect branch incorrectly classified as a function entry prevented meaningful late-game validation. The public correction uses the existing indexed-palette/immutable glyph safeguards adapted to the pinned renderer, and original control-flow boundary annotations. In the configuration, `function` supplies an original code interval and `skip` prevents the discovery algorithm from treating an address *inside* that interval as a standalone callable function. No original game instruction or event is replaced by these hints, and no undefined private runtime hooks or native replacement functions are imported.

Game-free software checks:

- Full Starlet fake-GLES renderer test suite passed. The inserted synthetic same-frame red→green→red CI4 texture mutation test fails against the old renderer and passes both corrected draw paths, restoring cached original colors without re-upload.
- GKD controls mapping tests passed on host and ARM64 QEMU (face and shoulder labels, Z on R2, normal D-pad-to-analog with L2 held digital D-pad).
- Config cache identity tests passed on host and ARM64 QEMU (same config stable, changed bytes and policy distinguish keys, missing config rejected).
- The full corrected source was rebuilt independently twice, with byte-identical results as above.

Re-run the synthetic controller and config tests after preparing:

    g++ -std=c++17 -Igekko/third_party/starlet/include -Igekko/frontend/src tools/test_pixel2_controls.cpp gekko/third_party/starlet/src/host/pad.cpp -o /tmp/tos-controls-test
    /tmp/tos-controls-test
    g++ -std=c++17 -ffunction-sections -fdata-sections -Igekko/recompiler -Igekko/backend/include tools/test_config_key.cpp gekko/recompiler/a64_translate.cpp -Wl,--gc-sections -o /tmp/tos-config-key-test
    /tmp/tos-config-key-test /tmp/tos-config-key-synthetic.txt
    cmake -S gekko/third_party/starlet -B build-starlet-tests -G Ninja -DSTARLET_TESTS=ON -DSTARLET_GLES=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build-starlet-tests --target starlet_gx_gles_renderer_tests -j4
    ./build-starlet-tests/tests/gx/starlet_gx_gles_renderer_tests

The desktop tests use synthetic inputs, not supplied game assets. Fake-GLES checks dispatch and texture-data behavior; it does not itself prove GPU rendering.

## Real GKD Pixel 2 validation

The byte-identical public source build was cold-translated using a local user-owned disc and scratch practice save, on a GKD Pixel 2 running ZyperOS 1.1.2. It booted the title/options/intro, with menu option labels restored. With corrected boundary hints, it then loaded a late-game Flanoir-area save, traversed the snowy world map, encountered and completed a real multi-enemy combat sequence with effects, victory UI, and returned to the world. This crosses the original `GXGetVtxAttrFmt` internal switch branch that had aborted. The private test save/captures and game files are not included.

The generic nonzero draw limiter can halve already-native 30 FPS scenes. Two 210-second real-device trials used the same public executable, starting practice save, warm cache seed and input route, with only the draw-limit argument changed. Across the 34 five-second reports after startup (35 seconds), the generic 30 limit averaged 14.41 reported drawn FPS, versus 27.29 with native cadence (`--draw-rate 0`); both averaged 59.89 game fields/second. The sampled world, battle effects, victory and map were visually reviewed, but encounter rosters were not identical and these are engine-drawn counts rather than measured physical display refresh. A third, separate experimental timestamp-paced candidate averaged 20.86 drawn FPS and was not adopted. This is why the generated launcher now uses native cadence, while continuing to target 30 FPS. It is not a claim of globally capped 30 FPS or parity with the private research build.

The late-game run booted Disc 1, requested Disc 2, completed the virtual cover cycle and the guest read Disc 2's ID, then loaded gameplay. This confirms that specific automatic swap path. A full playthrough, every transition, all control combinations and every save path have not been validated in this public revision. Continue testing before relying on the port for a complete campaign.

The upstream projects and original authors remain credited in [CREDITS.md](CREDITS.md). This verification concerns the self-contained public source pathway, not the separate PGO/cache-based private research builds.

## December 29 source-only host update

The root build now applies the upstream-compatible graphics lifetime fixes from Gekko [a5e6c93](https://github.com/Producdevity/gekko-recomp/commit/a5e6c9371547cbed63be7980ea4e33d39db2feb7) and [06584e4](https://github.com/Producdevity/gekko-recomp/commit/06584e451669f02ed22f8704247ac4fb86cf6487) (v0.5.1), retaining earlier pinned dependency APIs. They defer finish interrupts while a more recent draw-done is queued, and submit a complete pending gather before deciding whether the guest's wait is finished. This corrects a display-list lifetime risk; it does not change game logic. The synthetic upstream lifetime and pending-gather checks failed on the exact prior public ARM64 baseline, then passed on the new candidate. The pending-gather test changed from early finish asserted/32 bytes pending/token 43 (overwritten) to early finish clear/0 bytes pending/token 17 (original). The lifetime test changed from four failures to pass.

The runtime also backports the GameCube SI motor request sink from Gekko and the host SDL motor update from Starlet, preserving the older controller replies. Two synthetic tests verify command commit/no duplicates/independent slots/stop, and SDL virtual controller start/stop. These do not simulate or synthesize vibration for gameplay; physical Tales motor events are not independently confirmed. The included MIT controller-overlay remap/quit patch uses a dedicated RG28XX launcher flag for D-pad-as-analog synthesis and L2 alternate mode. Its eight upstream-format synthetic tests passed on ARM64 QEMU.

With the cross toolchain above, after preparing, re-run the port tests without a game disc:

    cmake -S . -B build-port-tests -G Ninja -DCMAKE_BUILD_TYPE=Release -DTOS_BUILD_PORT_TESTS=ON -DCMAKE_TOOLCHAIN_FILE=cmake/arm64-linux-gnu.cmake -DCMAKE_CROSSCOMPILING_EMULATOR='qemu-aarch64;-L;/usr/aarch64-linux-gnu'
    cmake --build build-port-tests --target tales-symphonia gx_pending_finish_run gx_lifetime_run test_si_motor test_controller_motor -j4
    SDL_VIDEODRIVER=dummy ctest --test-dir build-port-tests --output-on-failure

Use a native ARM64 development system by omitting the cross-toolchain and emulator arguments. SDL2 2.24 or later is needed for the optional virtual-controller test; older SDL2 or incompatible SDL2-compat variants report that test skipped. The runtime uses the existing host SDL2 interface.

A cold software-GLES ARM64 QEMU smoke with the user's own US revision 0 disc translated 3,576 original functions in a fresh local cache, booted GQSEAF, initialized the overlay, executed for 16 seconds and exited normally. No game captures, binaries, cache, saves or disc data are included. Software rendering is a startup smoke only, not a hardware FPS benchmark. Earlier actual GKD gameplay verification described above is of the prior public source version. The exact private optimized runtime and every scene in the new public integration have not been independently reproduced on handheld hardware.

The earlier town-only memo and battle-transition guard remain separate research because they depend on positively identified title-specific local routing; the public build does not silently enable them. No uncertain game-derived implementation or profile is newly exported.

### Mali render-pass integration

The public source now also adapts the previously hardware-tested generic Starlet [e88b8a2](https://github.com/Producdevity/starlet/commit/e88b8a2572605581f276832807271dae6f62f925) render-pass optimization to the older public pin. A depth-free segment can retain an existing color/depth EFB render pass instead of needlessly switching to the color-only target. Fully overwritten snapshot outputs do not require loading old pixels. The attachment changes, clears, copies, peeks and context/viewport boundaries of the public renderer are retained; the public optional render-divisor path explicitly ends its pass before reattachment. Full-quality rendering remains the default.

The complete fake-GLES renderer suite, including the upstream depth-free reuse/peek boundary and unread-snapshot tests, existing glyph/texture regressions and an added resize/reattach test, passed on the x86-64 host and under ARM64 QEMU. The ARM64 source candidate linked and cold-translated 3,576 functions from the player's own disc, booted and exited normally after a 16-second software-GLES smoke. The hardware results in the [December 25 research report](research/updates/20261225-starlet-mali-renderpass/README.md) apply to that distinct private production version; no FPS gain is claimed for this public adaptation without a new matched device run. This is generic renderer code, not a guest hook.

To rerun the host fake-GLES checks:

    cmake -S gekko/third_party/starlet -B build-gles-tests -G Ninja -DSTARLET_HOST=OFF -DSTARLET_GLES=ON -DSTARLET_TESTS=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build-gles-tests --target starlet_gx_gles_renderer_tests -j4
    ./build-gles-tests/tests/gx/starlet_gx_gles_renderer_tests

The main port remains a standalone source build, with ordinary in-game card saves. No game-bearing runtime artifacts are tracked or distributed.

Independent clean-source rebuild of this update: two separately prepared ARM64 builds (fresh dependency fetch for the independent clone) completed all 134 requested runtime/test build steps, and the final executables were byte-identical, SHA-256 `f59539b92ef7d6a2089f74d3af01c070afde18579ee1c86910175ef26f6ba038` under the documented compiler/SDK. All four port CTests passed from the clean build. The earlier host timing/backport-only build also reproduced byte-identically before applying the Mali adapter. The setup script validated both supplied USA revision 0 disc headers and ARM64 ELF, staged a private muOS one-disc test package, and generated a shell-syntax-valid launcher with the dedicated RG28XX input profile and native drawing cadence. This validates the source-to-layout pathway, not a new physical RG28XX build test.

The separate local GKD timing-only runtime also passed actual world-map gameplay at the normal 30 FPS cadence after the same timing backport. The newer public root has not yet had an independently matched handheld performance run; its software-GLES smoke and synthetic regressions are the verification of this exact build.
