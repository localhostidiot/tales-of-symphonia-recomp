# December 25: Mali render-pass lifetime backport (installed private build)

**Decision: promoted on GKD Pixel 2.** This selected backport of [Starlet e88b8a2](https://github.com/Producdevity/starlet/commit/e88b8a2572605581f276832807271dae6f62f925) is separate from the previous shader-sharing experiment, which was not promoted. It retains the color/depth EFB pass for depth-free draws when safe, avoiding unnecessary tile stores/loads on Mali, and invalidates fully overwritten snapshot targets. Copies, peeks, clears and context ownership retain the original boundaries. The original production glyph/palette guard remains in place. No game timing, hit detection, audio implementation, controller map, disc or save logic was replaced.

## Matched gameplay on real hardware

GKD Pixel 2, stock advertised CPU 1,512 MHz and memory 1,056 MHz during isolated QA, restored afterward. Both arms used the same scratch save, input replay, warm-cache copy, 30 FPS draw cap, full original-clock target, and identical synchronized encounter observer. Wall-time replay can select different formations; only formation 725, arena 12, monster 139 was used for the matched comparison below. Values are drawn FPS, not an independent pixel uniqueness hash. The first two consecutive roughly three-second combat windows are the measured interval:

| Runtime | Game speed | Drawn FPS | Combat ticks | Elapsed seconds |
|---|---:|---:|---:|---:|
| Exact prior installed glyph-safe control, matched repeat | 66.07% | 19.82 | 238 | 6.0035 |
| New render-pass candidate, first run | 99.37% | 29.73 | 359 | 6.0211 |
| New render-pass candidate, repeat | 98.63% | 29.26 | 356 | 6.0163 |

The two candidate runs passed the 97% / 27 FPS simultaneous target in these windows. The exact production control's other test selected different, lighter/faster encounters and is not included in the matched table. This is a substantial improvement in that one snowy encounter, not evidence of full speed across the entire campaign, four-enemy boss fights or all spell effects. The screenshots of both matched runs were inspected; character models, spell effects, health HUD and colored attack icon were present. Candidate world-map windows also reached 29.96–29.97 drawn/unique swaps per second at nominal field cadence; movement routes diverged, so no universal town improvement is claimed. All four bounded runs exited normally, and the existing physical launcher kept its original audio/collision/settings; startup audio probe recorded some underruns, so no elimination of audio glitches is claimed.

## Source and verification

The full host fake-GLES regression suite passed with the production glyph flag enabled, including the official depth-free pass reuse, peek boundary and snapshot invalidate assertions, plus previous indexed-palette/source-mutation glyph regressions. ARM64 QEMU title-path startup and normal controlled shutdown passed. The private device executable was linked by replacing only the direct and renderer objects in the established optimized build, using existing PGO inputs. Its SHA-256 was `8f83e56d10cd3c5f79b188f46ca3946ed454074264bf5e098d61c261a3bfe149`; prior control `ac85ef0656a05143a329bd0e5e69070a6fdbd417b71a4eab16b04f4943a4d327`. No binaries, save files, screenshots, user data or game content are distributed.

- `exact-release-mali-backport.patch`: targeted source and regression-test adaptation of e88b8a2 to the older private production renderer. The stats ABI remains unchanged; pass counters are exposed by a separate getter.
- `glyph-source-prerequisite.patch`: the preceding same-frame 24x24 CI4 glyph source correctness fix; it is already present in the reference base and must **not** be applied a second time.
- `reference-base/`: exact six source/test prerequisites of the tested patch (upstream GPL-3.0 code and local changes), under the corresponding Starlet paths. For a patch check, copy this directory to a scratch tree and run `patch -p1 --dry-run < exact-release-mali-backport.patch` from that tree with the patch's actual path. The reference files are not a standalone Starlet build.
- `SOURCE-SHA256.txt`: checksums of the source prerequisites and patches.

The public root build remains the documented earlier baseline; the private optimized build additionally uses local disc-derived analysis and PGO inputs that are not published here. This update therefore supplies the exact renderer source adaptation and measured results without claiming the root public build reproduces that binary.

Credits: Producdevity and the upstream Starlet contributors for the render-pass optimization, Gekko Recomp and Starlet runtime; see [CREDITS.md](../../../CREDITS.md) for all previously used sources, including the SBC handheld development reference.
