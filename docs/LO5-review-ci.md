# LO5: Review, Inspection and the CI Pipeline

> **IDs:** QA-1 frame time (p95 <= 16.7 ms), QA-2 download size, QA-3 portability, QA-4 fire rate, QR-1 easy to learn, QR-2 clear feedback. All IDs (FR, G, D, U, S, R, C): [README.md](README.md#id-key).

Builds on [LO3-results.md](LO3-results.md) and [LO4-evaluation.md](LO4-evaluation.md).
LO4 left limitations that more tests can't close cheaply:
- **[G1](LO4-evaluation.md#g1):** the wiring around the seams is untested.
- The **8 equivalent mutants**, 5 of which are only harmless while values stay in range (e.g. HP never below 0).
- **[D6](LO3-results.md#d6):** the performance failure has a *symptom* but no *cause*.
- **[G7](LO4-evaluation.md#g7) / [G10](LO4-evaluation.md#g10):** no sanitizers and no CI.

This LO covers the first three with a checklist inspection and the last two with a CI
pipeline.

## 1. Review and inspection (5.1)

### 1.1 Technique and scope
- **Technique: checklist-based inspection** (Pezze & Young ch. 18), plus static analysis
  tools.
  - Every checklist item comes from a requirement or from a test gap that LO4 found, so
    the review targets the code that testing covers worst.
  - The static analysis is the *tool-assisted* part, and it is cheap enough to run in
    CI later.
- **Scope (limited to about 3 h, one reviewer):**
  - The four ECS systems that call the tested seams:
    - [`weapons/pistol.c`](../src/game/weapons/pistol.c)
    - [`player/collector.c`](../src/game/player/collector.c)
    - [`enemy/enemy.c`](../src/game/enemy/enemy.c)
    - [`core/game.c`](../src/game/core/game.c) (game loop and restart)
  - The per-frame render path for enemies ([`enemy/enemy_anim.c`](../src/game/enemy/enemy_anim.c), [`core/shadows.c`](../src/game/core/shadows.c)), for [D6](LO3-results.md#d6).
  - Every place that changes HP, ammo or cooldown (behind the equivalent mutants).
  - This is about 1,340 of the roughly 5,600 lines of source. Everything else was
    covered only by static analysis.

### 1.2 Checklist
| # | Criterion | Why (source) |
|---|---|---|
| C1 | Every argument passed into a seam (`pistolTick`, `collectorTick`, `enemyNextState`, `enemyAIActive`, `gameOutcomeLatch`) comes from the right component or flag, and input only works while the round is playing | [G1](LO4-evaluation.md#g1): no automated test checks this connecting code |
| C2 | Every place that sets HP, ammo, magazines or cooldown keeps them >= 0, and ammo never goes above `magCapacity` | The 5 value-range equivalent mutants (LO4 section 3.2) |
| C3 | Every per-round field is reset on restart, including module-level `static` state | [FR-6](LO1-requirements.md#fr-6) |
| C4 | Every timer and simulation step uses the same clamped `dt` | [QA-4](LO1-requirements.md#qa-4), [FR-10](LO1-requirements.md#fr-10) |
| C5 | Pointers from `ecs_get` and `malloc` are checked, or a comment says why they can't be NULL | [FR-9](LO1-requirements.md#fr-9), robustness |
| C6 | Code that runs every frame doesn't repeat work per enemy, allocate memory every frame, or make all enemies do expensive work on the same frame | [QA-1](LO1-requirements.md#qa-1), [D6](LO3-results.md#d6) |
| C7 | Release builds expose no debug or cheat inputs that affect the outcome | [FR-5](LO1-requirements.md#fr-5) (result integrity) for the public [itch.io](https://metinis.itch.io/friday13th) build |
| C8 | Rule constants are named in headers rather than hidden in system files; comments are professional | Maintainability; [QR-2](LO1-requirements.md#qr-2) tuning |

### 1.3 Results: inspection findings
| ID | Location | Item | Finding | Severity | Action |
|---|---|---|---|---|---|
| <a id="r1"></a>**R1** | [`enemy_anim.c:225`](../src/game/enemy/enemy_anim.c#L225), [`shadows.c:177/192`](../src/game/core/shadows.c#L177), [`enemy_anim.c:181`](../src/game/enemy/enemy_anim.c#L181) | C6 | **Likely cause of [D6](LO3-results.md#d6).** Each enemy's animation is recalculated on the CPU 5 times per frame: once for the screen and once for each of the 4 shadow layers. Details below the table | **High** ([QA-1](LO1-requirements.md#qa-1) fails) | Proposed: animate each enemy once per frame and reuse the result for every shadow layer (~0.5-1 day) |
| <a id="r2"></a>R2 | [`shadows.c:220`](../src/game/core/shadows.c#L220) | C6 | `shadowsDrawModel` allocates and frees memory (`MemAlloc`/`MemFree`) on every draw, i.e. per enemy, per shadow layer, per frame | Low | Proposed: a fixed-size buffer on the stack |
| <a id="r3"></a>R3 | [`enemy.c:194-197`](../src/game/enemy/enemy.c#L194-L197) | C6 | Every enemy starts with `sightCheckTimer = 0`, so all their line-of-sight raycasts run on the same frame every 0.2 s. The burst grows with the number of enemies | Low | Proposed: give each enemy a random start time in `spawnEnemy` |
| <a id="r4"></a>**R4** | [`core/game.c:356-357`](../src/game/core/game.c#L356-L357) | C4 | `ecs_progress` got the raw `GetFrameTime()`, while `gameRun` capped its own `dt` at 0.1 s. After a stall ([S6b](LO3-results.md#s6b) logged ~900 ms frames), the cigarette timer, withdrawal, animations and enemy steering would all jump one huge step. Physics was safe only because it has its own cap ([FR-10](LO1-requirements.md#fr-10)) | Medium | **Fixed:** systems and timers now share one `dt`, capped at `MAX_FRAME_DT`. No unit test, because this is connecting code ([G1](LO4-evaluation.md#g1)); checked by reading the code, a rebuild and a smoke run |
| <a id="r5"></a>R5 | [`pistol.c:67-68`](../src/game/weapons/pistol.c#L67-L68) | C1 | Firing only checks `mouseLocked`, and reloading checks nothing, so the player can shoot and reload during the intro and end screen. An enemy shot then switches to CHASE and is reset straight away by `enemyAIActive` | Low | Accepted. Could check `gameIsPlaying` later |
| <a id="r6"></a>R6 | [`collector.c:73`](../src/game/player/collector.c#L73) | C1 | Pickup doesn't check `active`, so cigarettes can be collected during the intro, the end fade or while smoking, and the count can go over 13 | Low | Accepted: the latch ([D3](LO3-results.md#d3) fix) keeps the result. Already tested by `more_than_13_cigs_still_wins` |
| <a id="r7"></a>R7 | [`collector.c:69`](../src/game/player/collector.c#L69) | C1, C8 | Timer expiry writes `health = 0` directly instead of calling `healthDamage`, so a timer death gets no hurt flash. This matches playtest finding [U5](LO3-results.md#u5) (damage feedback weak) | Low | Proposed with the [U4](LO3-results.md#u4)/U5 fixes |
| <a id="r8"></a>R8 | [`core/game.c:361-364`](../src/game/core/game.c#L361-L364), [`game.c:172`](../src/game/core/game.c#L172) | C7 | The debug keys **H** (spawn cigarette), **G** (spawn enemy), **P** (AI off) and **F1** work in the release and web builds. A player can press H then E 13 times and win in seconds | Medium | Proposed: only build them with `-DDEBUG_KEYS`. Kept for now because the manual checks [S1](LO3-results.md#s1)-S3 need them; my release decision |
| <a id="r9"></a>R9 | [`enemy.c:113-114`](../src/game/enemy/enemy.c#L113-L114) | C5 | `ecs_get(HealthComp)` is dereferenced without a NULL check. It is safe only because `spawnEnemy` always adds `HealthComp` | Low | Accepted. Comment or `assert` proposed |
| <a id="r10"></a>R10 | [`enemy.c:72`](../src/game/enemy/enemy.c#L72) | C8 | Unprofessional comment on the enemy mass | Trivial | **Fixed:** comment removed |
| OK | [`health.c:16,25`](../src/game/character/health.c#L16), [`pistol_logic.c:14,18,19,23,24`](../src/game/weapons/pistol_logic.c#L14), [`collector.c:69`](../src/game/player/collector.c#L69) | C2 | All 6 assignments keep HP, cooldown, ammo and magazines >= 0, and the 2 decrements (`ammo--`, `magCount--`) only run when the value is > 0. Ammo is only ever set to `PISTOL_MAG` at the start or to `magCapacity` on reload ([`pistol_logic.c:24`](../src/game/weapons/pistol_logic.c#L24)) and otherwise only goes down, so it never exceeds `magCapacity` | - | The 5 value-range mutants really are equivalent. The other 3 (enum values, loop counter) follow from the code they sit in |
| OK | [`core/game.c`](../src/game/core/game.c) `gameRestart` | C3 | The restart zeroes the whole `Game` and runs `gameInit` again, and `withdrawalReset()` resets that module. The only other file-level state is render queues and loaded assets | - | [FR-6](LO1-requirements.md#fr-6) holds because the whole state is rebuilt. This agrees with [S1](LO3-results.md#s1)/S2 and the 300-cycle soak test |

**[R1](#r1) in detail.** Every enemy is added to `PASS_SHADOW`, and that pass is drawn once
per shadow layer (4 layers, called cascades). Each time, it calls `UpdateModelAnimation` on
the shared model, which in raylib moves the mesh to match the animation on the CPU
(skinning) and uploads it to the GPU again (`rmodels.c:2368`). So each enemy is animated 5
times per frame (1 world + 4 shadow). [S6b](LO3-results.md#s6b) measured 15.5 ms vs 4.0 ms (3.9x) in loaded frames.
That fits 5 animations per enemy, but it would fit 4 extra draw calls per enemy just as
well, so the ratio alone doesn't show that the animation is the cost. To confirm it: in a
fixed scene (10 enemies spawned with G, fixed view), log the shadow pass with `FRAME_LOG`
for the current build and for a build that calls `UpdateModelAnimation` once per frame and
reuses the pose for the 4 shadow layers. Both builds make the same draw calls. If the shadow
time drops to about the world-pass level, the animation is the cost; if it barely moves, the
draw calls are. The fix is then to animate each enemy once per frame and reuse the pose for
all shadow layers, or to draw an enemy only into the layers it overlaps (~0.5-1 day), and
re-measure at 0/5/10 enemies.

### 1.4 Results: static analysis (tool-assisted review)
| Tool | Scope | Result |
|---|---|---|
| `clang --analyze` (Clang Static Analyzer: null dereference, use-after-free, leaks, dead stores) | All 35 `.c` files in `src/` | **0 reports** |
| `clang -Wall -Wextra -Wshadow -Wfloat-equal -Wconversion` | All 35 files | 20 warnings |

Of the 20 warnings, 9 are deliberate `static_assert`s that our enums match JoltC's
([`physics.c:20-28`](../src/game/core/physics.c#L20-L28)), 7 come from JoltC's fixed callback/const API ([`physics.c`](../src/game/core/physics.c)), and 4 are
minor (a sign-compare in [`enemy_anim.c:82`](../src/game/enemy/enemy_anim.c#L82), two float `==` in debug UI, an int->float in
[`collector.c:30`](../src/game/player/collector.c#L30)). None of them is a defect.

### 1.5 Evaluation: what review added over testing
[S6b](LO3-results.md#s6b) showed *that* [QA-1](LO1-requirements.md#qa-1) fails and the profiler showed *where* (the shadow pass); reading
the code gave the likely *why* ([R1](#r1)), which still needs the A/B run above to confirm.
Review also found a wiring bug no test could see: [R4](#r4) sits in the call site, the
[G1](LO4-evaluation.md#g1) area, and unit tests pass `dt` straight into the seams whatever the game loop does.
It found issues outside every requirement's tests: cheating with debug keys ([R8](#r8)), and a
missing damage cue ([R7](#r7)) that the playtest also found ([U5](LO3-results.md#u5)). Through C2 it checked the
value-range claim behind 5 of the 8 equivalent mutants against the code. The static
analyser was cheap and found nothing real (0 reports, 20 explained warnings); here its
value is catching new bugs in CI.

**Limitations.** There was one reviewer, who also wrote the code (LO1 sec. 5), and I may
have focused on areas already known from LO4; a second reviewer is the main improvement.
The review covered about a quarter of the code in about 3 h, and rendering, the character
controller and the map loader were not inspected. There was no inspection meeting, and I
didn't measure defects per line of code.

## 2. CI pipeline design (5.2)

The pipeline runs on every push and pull request, and can also be started by hand:

1. **Build + unit tests:** `make test` (9 suites, 91 tests, ~30 s in CI). If this fails,
   the commit is marked as failed and the other two stages are skipped.
2. If stage 1 passes, two stages run side by side:
   - **Stage 2, sanitizers:** `make test-san` runs the unit tests with ASan + UBSan.
   - **Stage 3, mutation check:** `make mutation MUTATION_GATE=90` fails if the score is
     below 90%, and uploads `bin/mutation.txt`.
3. At the same time, independent of stage 1, two jobs build the shipped game:
   - **Stage 4, native game + integration tests:** `make dirs libs game` on Linux, then
     `make test-integration` against the real Jolt engine. The Jolt build is cached by its
     submodule commit, so it is only rebuilt when Jolt changes.
   - **Stage 5, web build:** `make web-libs` and `make web` with emscripten 3.1.74, then a
     check that `index.wasm` + `index.data` is at most 40 MB ([QA-2](LO1-requirements.md#qa-2)).

| Stage | Catches | Cost | Runs |
|---|---|---|---|
| 1. Build + unit tests | Regressions in the rules the unit tests cover ([FR-1](LO1-requirements.md#fr-1) to [FR-5](LO1-requirements.md#fr-5), [FR-7](LO1-requirements.md#fr-7) to [FR-9](LO1-requirements.md#fr-9), [QA-4](LO1-requirements.md#qa-4)), compile errors | ~1 min incl. checkout | Every push and PR |
| 2. Sanitizers | Memory errors and undefined behaviour that pass silently in a normal run ([G7](LO4-evaluation.md#g7)). MinGW has no sanitizer runtime, so CI is the only place they can run | ~1 min | Every push and PR, after 1 |
| 3. Mutation gate | A test suite that got weaker (deleted or loosened tests) even though everything still passes | ~2 min | Every push and PR, after 1 |
| 4. Native game + integration | Build and portability faults ([QA-3](LO1-requirements.md#qa-3), like [D8](LO3-results.md#d8)) and engine-level regressions (like [D5](LO3-results.md#d5)) | Builds every library; the Jolt build is cached between runs | Every push and PR |
| 5. Web build | Web build faults and a download over 40 MB ([QA-2](LO1-requirements.md#qa-2)) | Builds every library for the web from scratch on each run | Every push and PR |
| Performance ([QA-1](LO1-requirements.md#qa-1)) | Frame-time regressions | Needs a GPU, a display and fixed hardware | **Manual** per release (`FRAME_LOG` + [`frame_stats.py`](../tools/frame_stats.py)) |
| Playtest ([QR-1](LO1-requirements.md#qr-1)/2) | Usability | Needs people to judge | **Manual** per release ([playtest-protocol.md](playtest-protocol.md)) |

**Design choices:**
- **Linux runner with clang.** The sanitizers aren't available on MinGW, and clang 18
  accepts `-std=c23` (Ubuntu 24.04's gcc 13 doesn't).
- **Stages 1-3 fetch only the `flecs` and `raylib` submodules.** The unit tests need
  headers plus `flecs/distr/flecs.c` only; raylib calls are link-time stubs. Stages 4-5
  fetch everything. Stage 4 caches its Jolt build; stage 5 can't, because emsdk installs to
  a new folder on each run, which breaks a cached CMake build. Compiling raylib on Linux needs the X11/OpenGL headers, not a GPU.
- **Separate jobs, so a failed run shows which check broke.** Stages 2 and 3 run in
  parallel after stage 1 because they are independent.
- **Test levels follow the test pyramid.** Cheap, repeatable unit-level checks gate every
  commit; expensive or human-judged checks stay manual and run before each release, as set
  out in LO2.

## 3. Automating the testing (5.3)

Implemented in [`.github/workflows/ci.yml`](../.github/workflows/ci.yml), reusing the existing Makefile targets, so CI
and local runs are the same commands.

A commit **passes** only if it meets these levels, taken from the LO4 targets:
1. All unit tests pass, with no unexpected XPASS (the XFAIL guard from LO2).
2. ASan and UBSan are clean, with `-fno-sanitize-recover`, so any undefined behaviour stops the run.
3. The hand-picked mutation score is **>= 90%**.
   - New `--min-score` option in [`tests/mutation/run_mutants.py`](../tests/mutation/run_mutants.py), passed by
     `make mutation` (`MUTATION_GATE`, default 90).
   - The gate uses the *raw* score, which counts equivalent mutants as survivors, so the
     real score is never lower than the gate shows. It is 97.9% today.
   - The systematic set (`mutation-auto`, ~10 min) is not gated: 8 of its 19 survivors
     are known equivalent mutants, so a raw gate would be noisy. It stays a periodic
     manual run.

Verified locally: `make test` passes, `make mutation` passes at 97.9%, and
`make mutation MUTATION_GATE=99` fails with "mutation score 97.9% is below the gate of
99.0%".

## 4. Demonstrating the pipeline (5.4)

**Procedure used:**
1. Pushed `lo5` and expected all three jobs to pass.
2. For each patch in `docs/ci-demo/`, branched off `lo5`, applied it, committed and
   pushed, so each fault got its own run:
   `git switch -C demo-a lo5 && git apply docs/ci-demo/a-unit-outcome-not-latched.patch && git commit -am "CI demo (a)" && git push -u origin demo-a`
   (the same for `demo-b` and `demo-c`).
3. Recorded the run link and the failing job for each commit. The demo branches were
   never merged.

| Commit | Planted fault (why it is realistic) | Expected (checked locally first) | CI result |
|---|---|---|---|
| (none) `lo5` | - (the baseline) | All stages pass | **All passed** ([run](https://github.com/Metinis/EdJam2026-tests/actions/runs/45896933917), commit `dd69e65`). The first time the sanitizers ran on this code: clean |
| (a) `a-unit-outcome-not-latched.patch` | `gameOutcomeLatch` ignores the previous result, which brings back **[D3](LO3-results.md#d3)** (a "simplification" refactor) | **Stage 1** fails on 2 latch tests: `win_is_not_overturned_by_later_death` and `death_stays_latched_even_if_hp_recovers`. `make test` fails the same way locally | **Stage 1 failed** (`make: *** [Makefile:181: test] Error 1`); sanitizers and mutation skipped ([run](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897781033), commit `9d5dbdc`) |
| (b) `b-sanitizer-region-off-by-one.patch` | `region_create` allocates one byte too few (a classic off-by-one) | **Only stage 2** fails: ASan finds a heap-buffer-overflow when a test fills a region, e.g. `alloc_at_and_above_region_capacity`. Locally `make test` **passes**: the bug is silent without ASan | **Only stage 2 failed**: every suite printed `0 failed`, yet the sanitizer build stopped (`make: *** [Makefile:268: test-san] Error 2`). Stage 1 passed ([run](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897787964), commit `9c7a277`) |
| (c) `c-mutation-reload-tests-dropped.patch` | 8 pistol tests removed from `main` ("disabled as slow or flaky"), i.e. weakening tests to get a pass | **Only stage 3** fails: score 85.1% < 90%. Locally `make test` passes and `make mutation` fails at 85.1% | **Only stage 3 failed**: "mutation score 85.1% is below the gate of 90.0%"; [`pistol_logic.c`](../src/game/weapons/pistol_logic.c) fell to 4/11 (P1, P5-P10 survived). Stages 1 and 2 passed ([run](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897794968), commit `d09dadc`) |

**Result.** Every planted fault was caught by the stage designed for it, and the clean
baseline passed. Screenshots of the four runs are in
[evidence/ci/](evidence/ci/) (`LO5.pdf`, `Demo-A/B/C.pdf`).

Stages 4 and 5 were added after these demos. On their first run they failed and found a
real defect, [D8](LO3-results.md#d8): two files only compiled with clang 21 or newer, so the game had only
ever been built with one compiler version. After the fix all five jobs passed
([run](https://github.com/Metinis/EdJam2026-tests/actions/runs/46892589482), commit `794679d`).

An earlier attempt put all three patches in **one** commit (`be1fb98`, branch `demos`).
Only stage 1 failed, and stages 2 and 3 were skipped because they depend on it, which hid
the other two faults. Each fault therefore needs its own commit.

Each stage catches faults the earlier ones can't: (b) is invisible to plain tests, and (c)
to every pass/fail test, because the tests that remain still pass. The mutation gate is the
only automated defence against a test suite quietly getting weaker. While preparing (c),
removing only the 5 reload tests left the score at 93.6% because other tests overlap with
them; it took dropping 8 tests (P1 and P5-P9 then survived, plus the equivalent P10) to go
below the gate. The overlap is useful, but it also means a 90% gate on 47 mutants still
passes after a few tests are lost.

The pipeline would not catch [D6](LO3-results.md#d6) or other performance regressions, usability issues
([U1](LO3-results.md#u1)-U5), faults in the code that connects the game systems (like [R4](#r4), [G1](LO4-evaluation.md#g1)), a broken
Windows build (only Linux and the web are built in CI) or debug-key exposure ([R8](#r8)). The review
checklist (section 1.2) is the guard for these, applied to pull requests that touch the
systems.
