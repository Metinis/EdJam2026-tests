# LO5: Review, Inspection and the CI Pipeline

Builds on [LO3-results.md](LO3-results.md) and [LO4-evaluation.md](LO4-evaluation.md).
LO4 left limitations that more tests can't close cheaply:
- **G1:** the wiring around the seams is untested.
- The **9 equivalent mutants**, which are only correct while invariants hold.
- **D6:** the performance failure has a *symptom* but no *cause*.
- **G7 / G10:** no sanitizers and no CI.

This LO covers the first three with a checklist inspection and the last two with a CI
pipeline.

## 1. Review and inspection (5.1)

### 1.1 Technique and scope
- **Technique: checklist-based inspection** (Pezzè & Young ch. 18), supported by
  automated static analysis.
  - The checklist isn't generic. Every item comes from a requirement or from a test gap
    that LO4 found, so the review is aimed where testing is weakest.
  - The static analysis is the *tool-assisted* part, and it is cheap enough to run in
    CI later.
- **Scope (time-boxed, about 3 h, one reviewer):**
  - The four ECS systems that call the tested seams:
    - `weapons/pistol.c`
    - `player/collector.c`
    - `enemy/enemy.c`
    - `core/game.c` (game loop and restart)
  - The per-frame render path for enemies (`enemy/enemy_anim.c`, `core/shadows.c`), for D6.
  - The write sites of the invariants behind the equivalent mutants.
  - This is about 1,340 of the roughly 5,600 lines of source. Everything else was
    covered only by static analysis.

### 1.2 Checklist
| # | Criterion | Why (source) |
|---|---|---|
| C1 | Every argument passed into a seam (`pistolTick`, `collectorTick`, `enemyNextState`, `enemyAIActive`, `gameOutcomeLatch`) comes from the right component or flag, and input is gated on the game state | G1: no automated test sees this wiring |
| C2 | Invariants that make mutants equivalent (HP ≥ 0, ammo/mags ≥ 0, cooldown ≥ 0) hold at **every** write site | 9 equivalent mutants (LO4 §3.2) |
| C3 | Every per-round field is reset on restart, including module-level `static` state | FR-6 |
| C4 | Every timer and simulation step uses the same clamped `dt` | QA-4, FR-10 |
| C5 | Pointers from `ecs_get` and `malloc` are checked, or a comment says why they can't be NULL | FR-9, robustness |
| C6 | Hot per-frame paths have no per-entity cost multipliers, no per-frame heap allocation, and no synchronised work bursts | QA-1, D6 |
| C7 | Release builds expose no debug or cheat inputs that affect the outcome | FR-5 (result integrity) for the public itch.io build |
| C8 | Rule constants are named in headers rather than hidden in system files; comments are professional | Maintainability; QR-2 tuning |

### 1.3 Results: inspection findings
| ID | Location | Item | Finding | Severity | Action |
|---|---|---|---|---|---|
| **R1** | `enemy_anim.c:225`, `shadows.c:177/192`, `enemy_anim.c:181` | C6 | **Cause of D6.** Every enemy is pushed into `PASS_SHADOW`, and that pass is replayed once **per cascade** (4 cascades). Each replay calls `UpdateModelAnimation` on the shared model, which in raylib does **CPU skinning and re-uploads the vertex buffers** (`rmodels.c:2368`). So each enemy is skinned 5 times per frame (1 world + 4 shadow). This predicts the shadow pass costing about 4× the world pass in loaded frames, and S6b measured 15.5 ms vs 4.0 ms (3.9×) | **High** (QA-1 fails) | Proposed: skin each enemy once per frame and reuse the pose for all cascades, or draw an enemy only into the cascades its bounds overlap. ~0.5–1 day; re-measure at 0/5/10 enemies |
| R2 | `shadows.c:220` | C6 | `shadowsDrawModel` does a `MemAlloc`/`MemFree` per draw, i.e. per enemy × cascade × frame | Low | Proposed: a fixed-size stack buffer |
| R3 | `enemy.c:193-196` | C6 | Every enemy starts with `sightCheckTimer = 0`, so all line-of-sight raycasts fire on the **same frame** every 0.2 s: a burst that grows with enemy count | Low | Proposed: random initial phase in `spawnEnemy` |
| **R4** | `core/game.c:353` | C4 | `ecs_progress` was given the **raw** `GetFrameTime()`, while `gameRun` clamped its own `dt` to 0.1 s. After a stall (S6b logged ~900 ms frames), the cigarette timer, withdrawal, animations and enemy steering would all take one huge step. Physics was safe only because it has its own clamp (FR-10) | Medium | **Fixed:** one `MAX_FRAME_DT`-clamped `dt` for systems and timers. There's no unit test because this is wiring (G1). Verified by inspection, a rebuild and a smoke run |
| R5 | `pistol.c:67-68` | C1 | Firing is gated on `mouseLocked` only, and reload is not gated at all, so the player can shoot and reload during the intro and end screen. An enemy shot then is set to CHASE and immediately reset by `enemyAIActive` | Low | Accepted. Noted as a candidate to gate on `gameIsPlaying` |
| R6 | `collector.c:74` | C1 | Pickup isn't gated on `active`. Cigarettes can be collected during the intro, the end fade or while smoking, so the count can exceed 13 | Low | Accepted: the latch (D3 fix) keeps the result. Already covered by `more_than_13_cigs_still_wins` |
| R7 | `collector.c:70` | C1, C8 | Timer expiry writes `health = 0` directly instead of calling `healthDamage`, so a timer death gets **no hurt flash**. This matches playtest finding U5 (damage feedback weak) | Low | Proposed with the U4/U5 fixes |
| R8 | `core/game.c:357-360`, `game.c:167` | C7 | The debug keys **H** (spawn cigarette), **G** (spawn enemy), **P** (AI off) and **F1** work in the release and web builds. A player can press H then E 13 times and win in seconds | Medium | Proposed: compile them out unless `-DDEBUG_KEYS`. Kept for now because the manual system tests S1–S3 rely on them; the fix is a release decision |
| R9 | `enemy.c:112-113` | C5 | `ecs_get(HealthComp)` is dereferenced without a NULL check. It is safe only because `spawnEnemy` always adds `HealthComp` | Low | Accepted. Comment or `assert` proposed |
| R10 | `enemy.c:71` | C8 | Unprofessional comment on the enemy mass | Trivial | Proposed: reword |
| ✓ | `health.c:16,25`, `pistol_logic.c:14,19,24`, `collector.c:70` | C2 | **All 6 write sites keep HP ≥ 0, cooldown ≥ 0 and ammo/mags ≥ 0** (decrements are guarded by `> 0`) | — | Invariants hold, so the 9 mutants really are equivalent in this code |
| ✓ | `core/game.c` `gameRestart` | C3 | The restart zeroes the whole `Game` and re-runs `gameInit`, and `withdrawalReset()` resets the module state. The only other file-scope state is render queues and loaded assets | — | FR-6 holds by construction, which agrees with S1/S2 and the 300-cycle soak |

### 1.4 Results: static analysis (tool-assisted review)
| Tool | Scope | Result |
|---|---|---|
| `clang --analyze` (Clang Static Analyzer: null dereference, use-after-free, leaks, dead stores) | All 35 `.c` files in `src/` | **0 reports** |
| `clang -Wall -Wextra -Wshadow -Wfloat-equal -Wconversion` | All 35 files | 20 warnings |

The 20 warnings break down as follows:
- **9 false positives:** `-Wenum-compare` at `physics.c:22-30`. These are deliberate
  `static_assert`s that our enums match JoltC's.
- **4 forced by the API:** unused callback parameters (`physics.c:229/233`). The
  signatures are fixed by JoltC.
- **3 const-discards:** `physics.c:553-573`, on the JoltC API. Low.
- **1 sign-compare:** `enemy_anim.c:82`. Low.
- **2 float `==`:** `debug_ui.c:123,155`, in debug UI only.
- **1 int→float:** `collector.c:31`. Harmless.

None of these is a defect.

### 1.5 Evaluation: what review added over testing
- **It found the cause of a test failure.** S6b showed *that* QA-1 fails and the profiler
  showed *where* (the shadow pass). Only reading the code showed *why*: a 5× skinning
  multiplier per enemy. Without R1, the fix would be guesswork.
- **It found a wiring defect that no test could see.** R4 sits in the call site, exactly
  the G1 area. Unit tests inject `dt` straight into the seams, so they pass whatever the
  game loop does.
- **It turned "equivalent under an invariant" into a checked claim.** C2 verified every
  write site, so the equivalent-mutant classification in LO4 is now justified, not
  assumed.
- **It found issues outside every requirement's test oracle:**
  - R8: cheating via debug keys.
  - R7: a missing damage cue, which matches U5 from the playtest. Two independent methods
    reaching the same finding raises confidence in it.
- **The static analyser was cheap but found nothing real.** With 0 analyzer reports and
  20 explained warnings, its value is as a regression guard in CI, not as a bug finder in
  this code base.

**Limitations:**
- There was a single reviewer, who is also the tester. That means no independent
  perspective, and possible bias towards the areas already known from LO4.
- The review was time-boxed to about a quarter of the code. Rendering, the character
  controller and the map loader were not inspected.
- There was no formal inspection meeting and no defect-density metric.
- A second reviewer, or a pair review of the R-findings, would be the next step.

## 2. CI pipeline design (5.2)

```
 push / pull request / manual
        │
        ▼
 ┌──────────────────────┐   fails → commit marked red, later jobs skipped
 │ 1. build + unit tests │   make test        (9 suites, 90 tests, ~10 s)
 └─────────┬────────────┘
           ├───────────────────────────┐
           ▼                           ▼
 ┌──────────────────────┐   ┌─────────────────────────────┐
 │ 2. ASan + UBSan       │   │ 3. mutation gate ≥ 90 %      │
 │ make test-san         │   │ make mutation MUTATION_GATE=90│
 └──────────────────────┘   │ uploads bin/mutation.txt     │
                            └─────────────────────────────┘
```

| Stage | Catches | Cost | Runs |
|---|---|---|---|
| 1. Build + unit tests | Rule regressions (FR-1 … FR-10 seams), compile errors | ~1 min incl. checkout | Every push and PR |
| 2. Sanitizers | Memory errors and UB that pass silently in a normal run (G7). MinGW has no sanitizer runtime, so **CI is the only place they can run** | ~1 min | Every push and PR, after 1 |
| 3. Mutation gate | A test suite that got **weaker** (deleted or loosened tests) even though everything still passes | ~2 min | Every push and PR, after 1 |
| Integration (Jolt) | Engine-level regressions (D5 class) | Jolt CMake build, ~10 min | **Not in CI.** Run locally with `make test-integration`. A cached nightly job is the next step |
| Performance (QA-1) | Frame-time regressions | Needs a GPU, a display and fixed hardware | **Manual** per release (`FRAME_LOG` + `frame_stats.py`) |
| Playtest (QR-1/2) | Usability | Human oracle | **Manual** per release ([playtest-protocol.md](playtest-protocol.md)) |

**Design choices:**
- **Linux runner with clang.** The sanitizers aren't available on MinGW, and clang 18
  accepts `-std=c23` (Ubuntu 24.04's gcc 13 doesn't).
- **Only the `flecs` and `raylib` submodules are fetched.** The unit tests need headers
  plus `flecs/distr/flecs.c` only; raylib calls are link-time stubs. That keeps checkout
  small and avoids building Jolt.
- **Separate jobs, so a red run names the broken quality check.** Stages 2 and 3 run in
  parallel after stage 1 because they are independent.
- **Test levels follow the test pyramid.** Cheap, deterministic unit-level checks gate
  every commit. Expensive or human-judged checks stay manual on a release cadence, as set
  out in LO2.

## 3. Automating the testing (5.3)

Implemented in `.github/workflows/ci.yml`, reusing the existing Makefile targets, so CI
and local runs are the same commands.

The **required level for a commit to be green** reuses the LO4 targets:
1. All unit tests pass, with no unexpected XPASS (the XFAIL guard from LO2).
2. ASan and UBSan are clean, with `-fno-sanitize-recover`, so any UB is fatal.
3. The hand-seeded mutation score is **≥ 90%**.
   - New `--min-score` option in `tests/mutation/run_mutants.py`, passed by
     `make mutation` (`MUTATION_GATE`, default 90).
   - The gate uses the *raw* score, which counts equivalent mutants as survivors. That
     makes it a conservative lower bound on the LO4 target. It is 97.9% today.
   - The systematic set (`mutation-auto`, ~10 min) is not gated: 9 of its 20 survivors
     are known equivalent mutants, so a raw gate would be noisy. It stays a periodic
     manual run.

Verified locally:
- `make test` passes.
- `make mutation` passes at 97.9%.
- `make mutation MUTATION_GATE=99` fails with "mutation score 97.9% is below the gate of
  99.0%".
- So the gate really does change the exit code.

## 4. Demonstrating the pipeline (5.4)

**Procedure:**
1. Push `lo5`. Expect all three jobs **green**.
2. `git switch -c ci-demo-broken`. Then, for each patch in `docs/ci-demo/`, apply it,
   commit and push, so each commit gets its own run:
   `git apply docs/ci-demo/<patch> && git commit -am "<patch>" && git push -u origin ci-demo-broken`
   - The patches are cumulative on the branch. Each commit's run is judged by the
     earliest failing stage.
   - Alternatively, branch each one off `lo5` for a clean comparison.
3. Record the run link and the failing job for each commit. Never merge the branch.

| Commit | Injected fault | Realistic because | Expected to fail | Checked locally | CI result |
|---|---|---|---|---|---|
| (none) `lo5` | — | Baseline | All green | All green | *(to fill)* |
| (a) `a-unit-outcome-not-latched.patch` | `gameOutcomeLatch` ignores the previous result (reintroduces **D3**) | A "simplification" refactor | **Stage 1**: the 3 latch tests, e.g. `win_is_not_overturned_by_later_death` | `make test` fails ✔ | *(to fill)* |
| (b) `b-sanitizer-region-off-by-one.patch` | `region_create` allocates one byte too few | Classic off-by-one | **Stage 2**: ASan heap-buffer-overflow when a test fills a region to capacity, e.g. `alloc_at_and_above_region_capacity`; stage 1 stays green | `make test` **passes** locally ✔ (the fault is silent without ASan) | *(to fill)* |
| (c) `c-mutation-reload-tests-dropped.patch` | 8 pistol tests removed from `main` ("disabled as slow or flaky") | Weakening tests to get green | **Stage 3**: score 85.1% < 90%; stages 1 and 2 stay green | `make test` passes, `make mutation` fails at 85.1% ✔ | *(to fill)* |

**What this shows:**
- Each stage catches a class of fault that the earlier stages can't:
  - (b) is invisible to plain tests.
  - (c) is invisible to *every* pass/fail test, because the tests that remain still pass.
- **The mutation gate is the only automated defence against a test suite quietly getting
  weaker.**
- A side finding from preparing (c): removing only the 5 reload tests left the score at
  93.6%, because other tests overlap with them. It took dropping 8 tests (P1, P5–P9
  survived) to cross the gate. The suite has useful **redundancy**, but the gate also
  tolerates losing a few tests, which is a limitation of a 90% threshold on 47 mutants.

**What the pipeline would not catch:**
- D6 and other performance regressions.
- Usability issues (U1–U5).
- Faults in the ECS wiring (R4-type, G1).
- Engine integration faults (D5-type, until the Jolt job exists).
- Debug-key exposure (R8).

The review checklist (§1.2) is the guard for these. It should be applied to pull requests
that touch the systems, so CI and review complement each other.

## 5. Portfolio draft: LO5 section

> **5.1 Review.**
> - **Method:** a checklist inspection (C1–C8) built from the requirements and from LO4's
>   test gaps, applied to the four seam-calling systems and the enemy render path (about
>   1,340 lines), plus Clang Static Analyzer and extended warnings over all 35 files.
> - **R1:** found the *cause* of the QA-1 failure. Each enemy is CPU-skinned 5 times per
>   frame (once per shadow cascade plus once for the world), which matches the measured
>   3.9× shadow/world ratio.
> - **R4:** a wiring defect (unclamped `dt` passed to every system), invisible to the
>   seam tests. Fixed.
> - **R8:** debug keys in the release build allow an instant win.
> - **R7:** a missing damage cue, matching playtest finding U5.
> - **Invariants:** verified at all 6 write sites, justifying the equivalent-mutant
>   classification in LO4.
> - Static analysis reported nothing real.
> - **Limitations:** one reviewer, a 3 h time box, about a quarter of the code.
>
> **5.2 Pipeline.** A GitHub Actions pipeline on Linux/clang with three jobs: build and
> unit tests, then ASan/UBSan and a mutation gate in parallel. Integration, performance
> and playtests are deliberately kept out of CI, with reasons (cost, hardware, human
> oracle).
>
> **5.3 Automation.** CI reuses the Makefile targets. A commit is green only if all 90
> unit tests pass, the sanitizers are clean and the mutation score is ≥ 90%
> (`--min-score`, verified to change the exit code).
>
> **5.4 Demonstration.** Three seeded commits each break a different stage:
> - a D3 regression → unit tests;
> - a one-byte allocation error, silent without ASan → sanitizers;
> - deleted tests that leave everything passing → mutation gate (85.1%).
>
> I also list what CI can't catch (performance, usability, wiring, engine integration)
> and which review item covers each.
