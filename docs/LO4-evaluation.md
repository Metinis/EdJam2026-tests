# LO4 — Evaluating the Limitations of the Testing Process

This builds on [LO3-results.md](LO3-results.md). It sets explicit **target levels** for
each kind of testing (§2) and compares what was achieved (§3), using statistics where the
evidence is a sample (performance, reliability). It also lists the **gaps** that remain
(§1) and what it would take to close them (§4).

Between LO3 and LO4, all four open defects were **fixed and re-tested**. That gives a
"target missed → fixed → re-measured" loop for the defect target.

Reproduce:

| Command | Output |
|---|---|
| `make test` | Unit tests |
| `make test-integration` | Integration tests (needs `make libs`) |
| `make coverage` | Coverage summary, [snapshot](coverage.txt) |
| `make mutation` | Mutation report, [snapshot](mutation.txt) |
| `python tools/frame_stats.py perf/run1.csv perf/run2.csv perf/run3.csv --target-ci 0.5 --spikes 6` | Performance statistics |

## 1. Gaps and omissions in the testing process (4.1)

| # | Gap | Consequence | Remedy (§4) |
|---|---|---|---|
| G1 | **Wiring around the seams is untested.** E.g. `pistolSystem` → `pistolTick` inputs, `collectorSystem` → `collectorTick` | A wrong argument (e.g. ignoring `mouseLocked`) passes every automated test | Input stubs + ECS-level tests |
| G2 | **No headless input.** raylib's `IsKeyPressed`/`IsMouseButtonDown` can't be driven, so whole systems can't run in tests | System tests (S1–S6) are manual, slow and not repeatable | Input abstraction or replay harness |
| G3 | **Enemies aren't gated on `gameIsPlaying()`.** D3 was fixed by latching the outcome, but enemies can still hit during the end fade, and FR-5's "no damage before play starts" was never tested | A future change could reintroduce outcome or HP side-effects | Gate `enemySystem` + scenario test |
| G4 | **Performance was measured on one machine**: a fast 240 Hz dev PC with vsync on, a hand-played route, 3 runs of different lengths | QA-1 says nothing about min-spec or browser players. The confidence interval is wide | Scripted route; ≥ 10 runs; min-spec + web runs |
| G5 | **No coverage of real game systems.** Integration coverage of `physics.c` failed: gcc can't compile the JoltC headers, and clang's profiling runtime isn't installed | Structural adequacy is known only for the seams | `compiler-rt` + `llvm-cov`, or measure in Linux CI |
| G6 | **The memory-failure path is untested.** The new `malloc` NULL checks never run (mutant A6 survives; arena branch coverage 75%) | Out-of-memory behaviour is unverified | Fault injection with `-Wl,--wrap=malloc` |
| G7 | **Sanitizers never actually ran** (MinGW has no ASan/UBSan runtime) | Memory and UB faults outside tested assertions could go unseen | Run `make test-san` in Linux CI (LO5) |
| G8 | **Hand-written mutation operators** (47 mutants) | The score reflects my own idea of likely faults | A mutation tool (e.g. Mull) for systematic operators |
| G9 | **No usability testing** (QR-1/2) | Learnability and feedback are unverified | 3–5 person think-aloud playtest |
| G10 | **No CI.** Everything runs locally and by hand | Regressions are only caught when someone remembers to run the tests | CI pipeline (LO5) |

## 2. Target levels (4.2)

Targets are set by **risk** and by what is **realistic** for a small game that is shipped
publicly but isn't safety-critical. They're the levels I'd expect in production, not just
what was reached here.

| Area | Target | Why this level |
|---|---|---|
| Requirement coverage | Every FR has an automated test; every system-level FR also has a scripted manual test | Untested requirements give no evidence at all |
| Structural, seams | 100% of *feasible* branches | Small pure functions: anything less means an unexamined rule |
| Structural, game systems | ≥ 70% line coverage | Rendering and audio code has no useful oracle, so 100% would be wasted effort |
| Fault detection | Mutation score ≥ 90%, excluding equivalent mutants | Shows the oracles actually notice faults; coverage alone doesn't (LO3) |
| FSM | 100% transition coverage | The FSM is small and explicit, so every edge is cheap to cover |
| Defects | 0 open **high**-severity defects at release | D3 (wrong result shown) and D5 (visible jitter) are high; D1 (UB, no symptom yet) and D2 (no caller passes negative damage) are low |
| FR-6 reliability | Per-restart failure probability ≤ 1% (95% upper bound) | A restart happens every round; at 1% a player would hit a failure about once per 100 rounds |
| QA-1 performance | p95 frame time ≤ 16.7 ms on **min-spec** hardware **and** in the browser, with the 95% CI half-width on p95 ≤ 0.5 ms | Players notice p95 stutter more than the mean. A CI target makes "pass" mean something with few runs |
| QA-2 download | ≤ 40 MB for the web build | itch.io players on slow connections |

## 3. Achieved vs. target (4.3)

| Area | Achieved | Met? | Explanation |
|---|---|---|---|
| Requirement coverage | FR-1…FR-10 automated except FR-6 at system level; S1–S6 scripted | **Mostly** | FR-6's game-state restart is manual only (G2); its physics part is automated |
| Structural, seams | 100% of feasible branches in 6 of 8 files | **Mostly** | `enemy_fsm.c` 95%: the only miss is the `return` after an exhaustive `switch` (infeasible). `arena.c` 75%: the new OOM paths (G6). `health.c` 64%: its HUD drawing is stubbed by design |
| Structural, game systems | Not measured | **No** | Tooling gap (G5), not a test gap. Integration tests do exercise `physics.c` |
| Mutation score | **45/47 = 95.7%**; 45/46 = 97.8% excluding the equivalent P10 | **Yes** | Survivors: P10 is equivalent (cooldown < 0 behaves as 0); A6 is the untestable OOM path (G6). Mutant R4 survived first; a test was added and it is now killed |
| FSM transitions | 6/6 | **Yes** | |
| Defects | **Before:** 2 high (D3, D5) + 2 low (D1, D2) open → missed. **After:** 0 open; all 4 fixed and covered by regression tests | **Yes, after fixing** | See §3.1 |
| FR-6 reliability | 300 create/destroy cycles of the physics world, 0 failures → p_fail ≤ **1.0%** (95%, rule of three: 3/n) | **Yes** (physics layer) | Covers the physics layer only, not the whole `gameRestart`. Manual S1/S2 add 2 more successes |
| QA-1 threshold | Mean 4.99 ms (95% CI ± 0.93), p95 **8.00 ms** (95% CI ± 1.62), worst-run p95 8.67 ms; 1 frame of 44,530 over budget | **Yes** on the dev machine | About 2× headroom, but see the next two rows |
| QA-1 confidence | p95 CI half-width ± 1.62 ms against a target of ± 0.5 ms | **No** | Between-run SD of p95 is 0.65 ms, so **10 runs** are needed (5 for the mean); only 3 were taken |
| QA-1 hardware | One 240 Hz dev PC | **No** | No min-spec or browser runs (G4) |
| QA-2 download | **23.0 MB** (`index.data` 19.3 + `index.wasm` 3.3 + js/html) | **Yes** | Measured on the committed web build. Heap use not measured |

### 3.1 Defects: missed → fixed → re-measured

| ID | Severity | Fix | Evidence |
|---|---|---|---|
| D1 | Low | `Region.data` is `alignas(max_align_t)`, and allocation sizes are rounded up. Also added `malloc` NULL checks | `allocations_are_pointer_aligned` now passes across 8 sizes; regression mutant R1 killed |
| D2 | Low | Spec decision: damage ≤ 0 is invalid and ignored | `negative_damage_never_exceeds_max` and the new `non_positive_damage_is_ignored` pass; R2 killed |
| D3 | High | `gameOutcomeLatch` keeps the first result until restart; the game loop stores it in `Game.outcome` | 4 latch tests pass; R3 and R4 killed. The system re-test of S3 is still due (it confirmed the bug before the fix) |
| D5 | High | `physicsStep` resets `stepsThisFrame` on every call | `steps_this_frame_resets_when_no_step_runs` passes against real Jolt |

When the fixes went in, the old expected-fail tests reported **XPASS** and failed the
build until they were promoted to normal tests. This is the guard designed in LO2 doing
its job: a fixed defect can't stay silently listed as open.

### 3.2 What the performance data shows

The spike analysis (`--spikes`) shows that every slow frame is dominated by the **shadow
pass**:
- 10–16 ms on the slowest frames, against a typical 0.1 ms.
- Its median varies by run (0.10 / 2.39 / 0.96 ms).
- The slow frames cluster in short time windows (around 57 s in run 1, 20–23 s in run 2,
  around 51 s in run 3).

That pattern means frame cost depends on **where the player is** (which shadow casters are
in view), not on random OS hitches. This has two consequences:
1. Most of the between-run variance comes from the route, which is why a scripted route
   is needed before more runs are worth taking.
2. The shadow pass is where to look first if min-spec testing fails.

## 4. What it would take to reach the targets (4.4)

| Gap | Action | Effort | Closes |
|---|---|---|---|
| G1, G2 | Wrap raylib input behind a small `Input` struct filled by the game, with a stub filled by tests. Then run `pistolSystem` / `collectorSystem` in a headless flecs + Jolt world, the same pattern as `test_physics` | ~1 day | Requirement coverage (FR-6 automated); wiring faults |
| G2, G4 | A **replay mode**: record input per frame to a file and play it back deterministically (fixed dt, seeded RNG). That gives a scripted performance route and repeatable system tests | ~1–2 days | QA-1 confidence, S1–S6 automation |
| G4 | 10 replayed runs each on the dev PC, a min-spec laptop (integrated GPU) and the browser build. Report p95 with a 95% CI; also profile the shadow pass | ~½ day once replay exists | QA-1 hardware + confidence |
| G3 | Gate `enemySystem` on `gameIsPlaying()`, and add scenario tests for no damage during the intro or end | ~1 h | FR-5 fully |
| G5, G7 | Linux CI job: build the libs, run `make test-san` and integration tests, and collect coverage with `llvm-cov` or gcov (gcc-compatible JoltC build) | ~½ day (LO5) | Game-system coverage, sanitizers |
| G6 | Fault-injection test: link with `-Wl,--wrap=malloc` and a wrapper that fails on the n-th call | ~1 h | Arena OOM paths, mutant A6 |
| G8 | Run a mutation tool such as Mull over the seams and compare its score with the hand-seeded one | ~½ day | Mutation-score credibility |
| FR-6 | Extend the soak to the full `gameRestart` (once G1/G2 exist), with ≥ 300 cycles for the same 1% bound | ~1 h after G1 | FR-6 at system level |
| G9 | Think-aloud playtest with 3–5 people and a short questionnaire | ~2 h | QR-1/2 |

Given the time budget, I prioritised fixing the high-severity defects and the statistical
analysis over G1/G2. The replay harness is the single change that would close the most
gaps.

## 5. Portfolio draft — LO4 section

> **4.1 Gaps.** `docs/LO4-evaluation.md` lists ten gaps, each with its consequence and a
> remedy. The most significant:
> - the wiring around the tested seams is untested, and there is no headless input, so
>   system tests are manual;
> - performance was measured on one fast machine over a hand-played route;
> - neither toolchain could produce coverage of real game systems;
> - the new out-of-memory paths are untestable without fault injection;
> - the sanitizers never ran, and there is no CI.
>
> **4.2 Targets.** Each target is set by risk and realism: 100% of feasible branches in the
> seams, ≥ 70% line coverage of game systems, mutation score ≥ 90%, 6/6 FSM transitions,
> 0 open high-severity defects, restart failure ≤ 1% (95% bound), p95 ≤ 16.7 ms on
> min-spec hardware with a CI half-width ≤ 0.5 ms, and ≤ 40 MB download.
>
> **4.3 Achieved vs. target.** Met:
> - mutation 95.7% (97.8% excluding the equivalent mutant);
> - FSM 6/6;
> - 23 MB download;
> - restart reliability ≤ 1% from 300 failure-free cycles (rule of three);
> - the defect target, after fixing D1–D5 (the XFAIL tests turned XPASS and became
>   regression tests).
>
> QA-1 met its threshold (p95 8.0 ms) but **not** its confidence target: ± 1.62 ms from
> 3 runs, where the between-run SD implies 10 runs are needed. Spike analysis attributes
> the variance to a location-dependent shadow-pass cost.
>
> **4.4 Closing the gaps.** The plan is prioritised with effort estimates. An input
> abstraction plus a deterministic replay mode would automate the system tests and allow
> scripted, repeated performance runs. A Linux CI job would add sanitizers and game-system
> coverage. Malloc fault injection would cover the out-of-memory paths.
