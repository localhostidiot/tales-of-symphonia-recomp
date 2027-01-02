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

## December 30 portable geometry update and opt-in ZyperOS variant

The portable public source remains based on the pinned Gekko/Starlet dependencies above. This is not an export of the exact private GKD runtime: the latter also uses numerous locally linked objects, private caches and PGO profiles. The only newly promoted normal-build renderer change is the source-only, collision-safe geometry-table backport. It retains the stable first-occurrence ordering, checks complete record equality even after a hash collision, and leaves vertex/index output byte-equivalent. Disable it with `TOS_GEOMETRY_TABLE=0` to compare the original algorithm. The private GKD implementation improved selected cold transitions; the public backport has no new physical performance claim. Private stale-DMA/rephase/audio behavior, title-specific diagnostic hooks, and rejected experiments are not claimed or silently included in the public release.

Both default and optional `-DTOS_ZYPEROS_STATE=ON` builds linked all 126 ordinary runtime build steps using the documented cross toolchain. The optional mode is independently selected at build time; it discovers the ZyperOS SDL state participant API only if firmware supplied `ZY_STATE_FDS`. It intentionally uses a synchronous GX/GL boundary on that older portable source, not the faster private asynchronous experimental branch. The state participant refuses startup requests before the guest reaches a retrace; GL fences and mappings are retired/converted into process-owned copies, the guest clock is frozen/rebased, the firmware-owned request pipe is observed but never consumed, and glibc free heap pages can be released only during the checkpoint handoff. No firmware binary or code is supplied or changed.

A second fresh source checkout fetched the same pinned dependencies, applied the final source patches, copied the tracked extra headers, ran the full public `setup_port.py` entry point twice (normal and opt-in state), and verified the prepared-source lock in both cases. Each locally staged ARM64 executable was byte-identical to its independently built test executable using this exact toolchain:

- Normal: SHA-256 `4c8c04278dab764d83065991d4c93f7658f6eec90b6f1c1a321c5ddff463f5bc`.
- Opt-in checkpoint: SHA-256 `945128ef5797bc22b11d52c876ae1df9d07932728657691203588fd5f4ca4ffe`.

The staged files are private local outputs (the user's own Disc 1 ISO, text configuration, locally built executable, and launcher). No binaries, translated assets, ROMs, game music, samples, recordings, saved data, private caches or logs are published. Disc 2 is optional and follows the existing supported local staging path.

Each mode passed all 5 ARM64 QEMU game-free test targets: `test_geometry_table` (2,688 exact vertex-byte/index comparisons, including deliberately complete hash collisions), pending gather, graphics lifetime, SI motor commands, and SDL virtual-controller handling. Re-run using the previous test commands, adding `test_geometry_table` to the build list. For the optional variant select a separate CMake build directory and set `-DTOS_ZYPEROS_STATE=ON`. The compiler may produce different binaries with a different SDK.

Both modes cold-translated 3,576 functions from the local owned USA Disc 1 in isolated private caches in ARM64 QEMU with software GLES. Both ran 25 seconds and exited normally, retaining the scratch ordinary memory-card save path. For the optional mode, a synthetic SDL checkpoint ABI shim sent separated pipe requests and verified participant registration, accepted `can`, `letgo` then reverse-order `goon`, and the guest clock rebase. Source for the synthetic shim is in `tools/test_checkpoint_mock.c` (compile with the matching ARM64 C compiler as a local shared library; use only for development tests, never on a regular handheld launch). This checks the public runtime's callback entry point and resource-boundary behavior; it doesn't perform real CRIU serialization, physical sound/input/rumble, power-off, or native FPS testing. The tested private GKD variant is a distinct runtime, and the public optional variant needs a physical checkpoint/power cycle before it can be considered production-ready. See the README's manual firmware allow-list and rollback instructions. Ordinary memory-card saves remain the fallback and must be preserved.


### GX unsigned normal decoding

Accept the unsigned 8- and 16-bit normal component formats and apply the hardware's 7- and 15-bit fraction scales. The regression covers U8, S8, U16, S16 and F32 normals, normal/NBT/NBT3, direct and 8-/16-bit indexed inputs, with reserved formats still rejected. The exact failing ferry transition was replayed on an RG28XX using the equivalent decoder change and reached the next area without a GX failure. No game data, save files or executable is included.

Verified from a fresh source checkout: the pinned `prepare.py` finished and `prepare.py --verify` passed; both normal and `TOS_ZYPEROS_STATE=ON` ARM64 builds succeeded, all five existing ARM64 port tests passed in each variant, and the standalone Starlet GX vertex suite passed on x86-64 and ARM64/QEMU. To rerun the focused suite after preparing the source on your development machine:

```sh
cmake -S gekko/third_party/starlet -B build-vertex -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DSTARLET_TESTS=ON \
  -DSTARLET_GLES=OFF -DSTARLET_HOST=OFF
cmake --build build-vertex --target starlet_gx_vertex_tests -j4
ctest --test-dir build-vertex -R "^starlet_gx_vertex$" --output-on-failure
```

The unsigned normal scale was cross-checked against the [Dolphin Emulator](https://github.com/dolphin-emu/dolphin) vertex-loader reference; this is the small Starlet-specific decoder change, not imported game code.


### Checkpoint resident texture readback

After a genuine ZyperOS process-checkpoint takeback, a new Panfrost compute fence could fail immediately when a resident texture copy had to be written to guest RAM. The existing noncompute framebuffer path reads the same RGBA8 bytes; the correction selects that path only for resident materialization after successful state takeback, and preserves the original destination encoding, covered ranges and other render/readback paths. It is compiled out of the default ordinary build. No GPU clocks, resolution, guest timing, effects, audio or assets are altered.

A separate private GKD Pixel 2 build reproduced the failure twice from the same verified private checkpoint. Both matching framebuffer-readback trials passed the original boundary and real battle entry. The clean equivalent then passed actual checkpoint save, in-place takeback, load, cold title resume and cold combat resume. The original memory-card save files were preserved. The equivalent change in a separate private RG28XX build also loaded an ordinary save, created a firmware checkpoint, moved to the next scene, and loaded the checkpoint back to its original room with normal game timing and no GL failure. A subsequent complete save-and-quit and genuine cold resume reached an actual four-party Botta boss battle at 59.92–59.99 game updates per second and 29.8–30.0 drawn FPS, returned safely from the Tech menu to combat, and preserved the original ordinary memory-card files. The RG28XX test has not established that the original compute fault occurs on that device; the measured rate is that tested encounter, not a general speed claim. These are hardware results for the separate private builds, not a claim that this portable source export was physically tested or that heavy combat now holds full speed.

A game-free OpenGL ES 3.1 test compares the original synthetic RGBA8 texture bytes, the existing `packUnorm4x8` compute readback and `glReadPixels` byte-for-byte for 162 dimensions (including non-64-aligned widths and 640×480), 4,671,176 bytes total. It passed on software GLES. From a development machine with EGL/GLES headers and libraries:

    cc -O2 tools/test_resident_readback.c -o /tmp/tos-test-resident-readback -lEGL -lGLESv2
    EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 /tmp/tos-test-resident-readback

Both normal and opt-in ARM64 source builds linked 136 targets, including the five existing game-free port tests; all five passed in each mode under ARM64 QEMU. The normal ELF does not contain the checkpoint takeback callback; the optional ELF does. Both modes cold-translated 3,576 functions from the locally supplied own-disc image and exited normally after 25 seconds of software-GLES startup. The existing game-free firmware ABI mock accepted separate `can` and `letgo`, then reverse-order takeback and guest clock rebase on the optional build. This is not physical CRIU serialization or a device performance claim.

This is an exact synthetic byte check, not a hardware performance or checkpoint serialization benchmark. No private disc data, source derived from guest game code, saves, screenshots, logs, generated executables or cache are distributed.


### January 2 official Starlet texture and name-pool backports

This source-only update adapts [Starlet PR #11 (`d27b43e082a1981829b5c10e4d527e4cac22cd76`)](https://github.com/Producdevity/starlet/pull/11) and [PR #15 (`8c6fc34bfe7b5ecc1c978d7f6055a4b8df7b35f8`)](https://github.com/Producdevity/starlet/pull/15) to the existing pinned public Starlet. It computes each CMPR block palette once and decodes full or partial rows with the same model-specific interpolation, alpha and texel layout. The existing GLES name pool is resized from 64 to 1,024 names per kind, with asynchronous refill below half capacity rather than 16. This reduces avoidable synchronous name requests during scene transitions without reducing graphics quality. The existing geometry-table logic and checkpoint texture-readback safeguard remain intact; this is not a wholesale Starlet upgrade and does not separately import PR #12 or #14. The official PR #11 synthetic partial-block test is included (both color models, all widths and heights from 1 to 33), and the existing fake-GLES renderer suite tests the dispatch boundary rather than GPU pixels.

Equivalent targeted changes were deployed on a separate private RG28XX runtime, not this portable source build. With the same ordinary practice fixture, encounter formation, and 30 FPS cap, the first 24 active three-second combat windows gave:

| Scene | Baseline | Candidate |
| --- | --- | --- |
| Toize heavy battle | 94.977% game speed / 28.460 fresh FPS (three runs) | 96.748% / 28.996 FPS (two runs) |
| Mithos battle | 92.292% / 27.622 FPS (13 matched windows) | 92.560% / 27.753 FPS (13 matched windows) |

Toize improved 1.771 percentage points and 0.536 FPS; Mithos was effectively neutral. The combat runs are matched gameplay routes, not deterministically identical actor inputs or pixel comparisons. Cached-shader startup prelink increased from about 0.56–0.66 s to 1.67–1.68 s (approximately +1.05 s). This startup cost is separate from gameplay. The private RG build also passed actual firmware checkpoint save, load, complete save-and-quit, cold resume and normal shelf quit, preserving the ordinary memory-card hashes. The test device used a private experimental ZyperOS configuration; no public RG28XX ZyperOS release or universal checkpoint compatibility is implied. An independent GKD Cortex-A35 candidate booted the local owned disc under QEMU, performed a clean bounded exit, and passed the existing synthetic checkpoint handshake; no GKD hardware benchmark or deployment was performed. These measurements are of the separate optimized runtime, not a promise of FPS or checkpoint compatibility for a separately compiled portable source release.


The exact public source patch was applied from a fresh pinned dependency checkout and `tools/prepare.py --verify` passed. Both normal and `TOS_ZYPEROS_STATE=ON` ARM64 variants linked 136 targets, and all five existing game-free port CTests passed in each. The independent ARM64/QEMU Starlet texture suite (including the official partial-block regression) and fake-GLES renderer boundary suite both passed. To reproduce the focused tests:

    cmake -S gekko/third_party/starlet -B build-starlet-tests-arm -G Ninja -DCMAKE_BUILD_TYPE=Release -DSTARLET_TESTS=ON -DSTARLET_GLES=ON -DSTARLET_HOST=OFF -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/arm64-linux-gnu.cmake" -DCMAKE_CROSSCOMPILING_EMULATOR='qemu-aarch64;-L;/usr/aarch64-linux-gnu'
    cmake --build build-starlet-tests-arm --target starlet_gx_texture_tests starlet_gx_gles_renderer_tests -j4
    ctest --test-dir build-starlet-tests-arm -R '^(starlet_gx_texture|starlet_gx_gles_renderer)$' --output-on-failure

Exact private local ARM64 build SHA-256 values under the documented SDK (the ELF outputs are not published): normal `f7fa8614f91756049f334bc1c0a87ec5601f839081dbc85a59d67d5d7c22063d`; optional checkpoint `2ced12eaf354da83a2bbfc06bf4641715c3ea830881afc51c34aee78efe87bbf`.


Each exact rebuilt public mode also cold-translated 3,576 functions from the user's private, locally supplied USA Disc 1 image, booted GQSEAF under ARM64/QEMU with software GLES, ran for a bounded 25 seconds, and exited normally with scratch ordinary saves. The optional mode passed the existing independent `can` / `letgo` / reverse `goon` synthetic ABI handshake and guest-clock rebase. This is a local smoke test, not physical GPU performance, actual CRIU serialization, or full campaign validation. No game content or private diagnostic output is included.
