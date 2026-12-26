# December 25: upstream shader-program sharing evaluation

**Decision: not promoted.** At the time of this experiment the private GKD Pixel 2 build retained the earlier glyph/palette-safe runtime; a separate later [Mali render-pass optimization](../20261225-starlet-mali-renderpass/README.md) was subsequently promoted. This evaluation is a measurement report, not a new release or a patch integrated into the public baseline.

## Change under test

We evaluated Producdevity's [Starlet commit `3bf51cb`](https://github.com/Producdevity/starlet/commit/3bf51cb1776020136d50014ae1d70c6042f28f22), which aliases register-word keys only when generated shader source and the exact direct-program plan agree. The change also bounds aliases and removes them when the underlying program is evicted. Its upstream results on other games are not assumed to transfer to Tales.

To isolate this change, the official plan comparison and program-cache changes were adapted to the existing private renderer's older lookup structure. Only the two direct-program/renderer translation units were rebuilt in the matched control and candidate; existing audio, movie, glyph/palette, actor, timing and input fixes stayed unchanged. The public pinned dependency baseline is not the private tested binary.

The unmodified upstream tests for unused-register sharing, equal shader text with different plans, and eviction/recreation passed on the candidate. The old renderer failed the new unused-register-sharing test as expected. The existing host GLES boundary, indexed palette, and same-frame glyph source-change regression suite also passed. Both ARM64 control/candidate scratch startup runs reached the original title path and exited cleanly after 20 seconds under QEMU; this is not evidence of handheld FPS or real GPU image equivalence.

## Actual hardware measurements

GKD Pixel 2, Mali-G31 / Panfrost GLES 3.1, stock advertised 1,512 MHz CPU and 1,056 MHz memory settings during QA, restored after each run. Original game clock and the 30-FPS render cap were independent. Two paired, warm-cache snowy-overworld replays used scratch saves, never the player's save. Both builds finished each complete run cleanly. One pair used the release's passive battle observer; the second enabled identical diagnostic synchronized counters and encounter observation in both arms. Same input did not guarantee the same enemies or action timing.

| Warm route sample | Control | Shader-sharing candidate |
|---|---:|---:|
| First 180 s route, mean drawn FPS (including transitions) | 27.49 | 27.69 |
| Second 190 s route, mean drawn FPS (including transitions) | 27.20 | 27.16 |
| First route, frames taking >2 VI fields | 305 / 6,093 (5.0%) | 149 / 6,216 (2.4%) |
| Second route, frames taking >2 VI fields | 298 / 6,656 (4.5%) | 271 / 6,975 (3.9%) |
| First route, GL tasks >100 ms | 3 | 2 |
| Driver load time recorded within those tasks | 104 ms | 71 ms |
| Second route, GL tasks >100 ms | 2 | 2 |
| Driver load time recorded within those tasks | 86 ms | 74 ms |

These route summaries are directional: the first pair entered combat at different wall-clock times. The driver timings are only the durations reported within >100 ms tasks, not a full shader-link total. The first pair's copied warm program-key lists began at 645 entries and ended at 646 for both arms. A program *miss* can still share an existing program in the upstream implementation, so misses do not measure actual links. No general FPS win was established.

### Synchronized combat (second pair)

Measure original battle updates and actual unique swaps in the same ~3-second windows against the 97% game-clock / 27 unique-FPS acceptance floor. The formation, arena, selected monsters and native-counter milestones were observed, rather than assuming matching encounters from an input script.

The one verified shared snowy encounter was formation 725, arena 12, monster 139. The opening tick buckets below were supported by identical native gameplay/combat counter progression through 360 ticks, although specific actions and RNG may differ.

| Tick bucket | Control clock / unique FPS | Candidate clock / unique FPS |
|---|---:|---:|
| 0–180 | 97.74% / 29.29 (pass) | 99.99% / 29.97 (pass) |
| 180–360 | 102.24% / 30.31 (pass) | 96.76% / 28.67 (fail) |
| Both matched buckets | 2 / 2 pass | 1 / 2 pass |

The candidate's following, relative-only window was 93.07% / 27.89 unique FPS. A second control encounter (formation 723) averaged 100.00% / 29.80 unique FPS across two verified windows, both passing; the candidate encountered formation 721 instead, so that comparison is **not matched**. An attempted late-boss replay stopped on an empty load slot and did not produce a valid Mithos battle comparison. Previously documented dense formations and late bosses are not considered retested by this work.

The snowy world, colored attack effects/portraits and victory transitions looked normal in sampled captures; that is a spot check, not exhaustive palette or script certification. No coarse whole audio writes were dropped in either paired replay. Underrun frames were 484→672 on the first pair and 992→1,043 on the second; different route timing prevents attributing these differences to shader sharing. We retained the original runtime because the matched battle gate did not improve consistently, even though some sampled loading hitches were shorter.

## Reproduction and limitations

Keep the same verified game region, native implementation, original battle update counter, exact render output, warm-cache seed and supported clocks on both arms. Preserve title/save/combat transitions, compare actual formation and tick buckets, and record both the original clock and unique swaps in the same window. Separate cold caches from warm runs and do not substitute victory-screen FPS for combat. A large town and full late-game battle retest remain open. No game files, translated code, binaries, screenshots, saves, proprietary media, or raw QA artifacts accompany this report.

Credit: [Producdevity / Starlet](https://github.com/Producdevity/starlet) for the upstream shader-sharing implementation and tests, [Gekko Recomp](https://github.com/Producdevity/gekko-recomp) for the native ARM64 runtime, [SBC Handheld Development Skill](https://github.com/Producdevity/sbc-handheld-development-skill) for target QA guidance, and [Resonance](https://github.com/rowanG077/Resonance) for battle structure reference used in observation methodology.
