# LO4: Evaluating the Limitations of the Testing Process

This builds on [LO3-results.md](LO3-results.md). It sets explicit **target levels** for
each kind of testing (section 2) and compares what was achieved (section 3), using statistics where the
evidence is a sample (performance, reliability). It lists the **gaps** found (section 1), what was
done about each one, and what it would take to close the rest (section 4).

The evaluation ran in two rounds:
1. **Round 1:** the four open defects (D1, D2, D3, D5) were fixed and re-tested, giving a
   "target missed -> fixed -> re-measured" loop for the defect target.
2. **Round 2:** the gaps that were small enough for a coursework project were closed
   (G3, G5, G6, G8, plus test additions prompted by the new measurements). Larger ones are
   kept as documented limitations, with reasons.

Reproduce:

| Command | Output |
|---|---|
| `make test` | 9 unit suites |
| `make test-integration` | Jolt integration suite (needs `make libs`) |
| `make coverage` | gcov summary of unit-tested files, [snapshot](coverage.txt) |
| `make coverage-integration` | llvm-cov of `physics.c` via the integration suite, [snapshot](coverage-integration.txt) |
| `make mutation` | hand-seeded mutants, [snapshot](mutation.txt) |
| `make mutation-auto` | systematic relational-operator mutants, [snapshot](mutation-auto.txt) |
| `python tools/frame_stats.py perf/run*.csv --target-ci 0.5 --spikes 6` | Performance statistics |

## 1. Gaps and omissions in the testing process (4.1)

| # | Gap (as found) | Consequence | Status after round 2 |
|---|---|---|---|
| G1 | **Wiring around the seams is untested.** E.g. `pistolSystem` -> `pistolTick` inputs | A wrong argument (e.g. ignoring `mouseLocked`) passes every automated test | **Accepted limitation.** Headless ECS-level tests would need an input abstraction and most of the game linked into tests, which is too large for the scope. Partly covered instead by the LO5 review of the call sites and by S1-S5 in play |
| G2 | **No headless input**, so system tests can't be automated | S1-S6 are manual | **Accepted limitation.** Needs a replay system. S1-S6 are written as repeatable scripts with recorded results |
| G3 | **Enemies weren't gated on `gameIsPlaying()`** | Enemies could hit during the intro or end screen | **Closed.** New `enemyAIActive()` rule (decision-table test); `enemySystem` idles enemies when it is false |
| G4 | **Performance measured on one machine**, 3 hand-played runs | QA-1 confidence too low; nothing known about min-spec or browser | **Done on the dev PC; it overturned the pass.** 10 runs (section 3.3): QA-1 **fails** under enemy load (worst p95 21.07 ms, D6). Min-spec and browser still need other hardware |
| G5 | **No coverage of real game systems** | Structural adequacy known only for the seams | **Closed (measured).** `make coverage-integration` uses clang source-based coverage + llvm-cov (needed `compiler-rt`, `llvm-tools`, `lld`; gcc can't compile JoltC). The result prompted 4 new tests (section 3) |
| G6 | **Out-of-memory paths untested** (mutant A6 survived) | OOM behaviour unverified | **Closed.** `tests/test_arena_oom.c` uses fault injection via `-Wl,--wrap=malloc`; A6 now killed; arena 100% of feasible branches |
| G7 | **Sanitizers never ran** (no runtime on MinGW) | Memory/UB faults could go unseen, e.g. the off-by-one loop mutant below | **Addressed in LO5:** `make test-san` is CI stage 2 (Linux/clang); demo patch (b) shows it catching a fault that plain tests miss ([LO5-review-ci.md](LO5-review-ci.md) section 4) |
| G8 | **Hand-picked mutation operators** | Score reflects my own idea of likely faults | **Closed.** `make mutation-auto` generates every relational-operator replacement (120 mutants). 5 of its survivors showed real test gaps; 4 new tests now kill them |
| G9 | **No usability testing** | QR-1/2 unverified | **Partly closed.** [playtest-protocol.md](playtest-protocol.md) run with **2** people (target 3-5). QR-1 met (small sample, Q1 median 4.5). **QR-2 not met** (Q3 3.5, Q4 2.5). Found U1-U5, and independently confirmed D6 |
| G10 | **No CI** | Regressions only caught when tests are run by hand | **Addressed in LO5:** `.github/workflows/ci.yml` runs unit tests, sanitizers and a mutation gate (>= 90%) on every push |

## 2. Target levels (4.2)

Targets are set by **risk** and by what is **realistic** for a small game that is shipped
publicly but isn't safety-critical. They're the levels I'd expect in production, set
before looking at what was reached here.

| Area | Target | Why this level |
|---|---|---|
| Requirement coverage | Every FR has an automated test; every system-level FR also has a scripted manual test | Untested requirements give no evidence at all |
| Structural, seams | 100% of *feasible* branches | Small pure functions: anything less means an unexamined rule |
| Structural, game systems | >= 70% line coverage | Rendering and audio code has no useful oracle, so 100% would be wasted effort |
| Fault detection | Mutation score >= 90%, excluding equivalent mutants, for both the hand-seeded and the systematic set | Shows whether the oracles notice faults; LO3 showed coverage alone can't (mutant A1) |
| FSM | 100% transition coverage | The FSM is small and explicit, so every edge is cheap to cover |
| Defects | 0 open **high**-severity defects at release | D3 (wrong result shown) and D5 (visible jitter) are high; D1 and D2 are low |
| FR-6 reliability | Per-restart failure probability <= 1% (95% upper bound) | A restart happens every round |
| QA-1 performance | p95 frame time <= 16.7 ms on **min-spec** hardware **and** in the browser, with the 95% CI half-width on p95 <= 0.5 ms | Players notice p95 stutter more than the mean. A CI target makes "pass" mean something with few runs |
| QA-2 download | <= 40 MB for the web build | itch.io players on slow connections |

## 3. Achieved vs. target (4.3)

| Area | Achieved | Met? | Explanation |
|---|---|---|---|
| Requirement coverage | FR-1...FR-10 automated, except FR-6 at full-game level; S1-S6 scripted and executed | **Mostly** | FR-6's game-state restart is manual (G2); its physics part is automated (300 cycles) |
| Structural, seams | 100% of *feasible* branches in all 8 unit-tested files | **Yes** | Arena: 100% lines; the 2 untaken branches (`assert` failure, `if (prev)` false) are infeasible. `enemy_fsm.c` misses only the `return` after an exhaustive `switch`. `health.c`'s HUD drawing is stubbed by design |
| Structural, game systems | `physics.c`: **65.2% lines**, 81.8% functions, 39% branches. Before round 2: 58.1% lines, 65.9% functions | **No** (close) | Remaining misses are the ECS glue (`physicsStepSystem`, `updatePhysicsECS`, `destroyPhysicsEntity`: the G1 limitation) and the map-mesh loader. 4 tests added for body removal (FR-4), teleport (FR-6), interpolation alpha (D5) and impulses |
| Mutation, hand-seeded | **46/47 = 97.9%** (round 1: 45/47) | **Yes** | The OOM test now kills A6. Only P10 survives, and it is equivalent |
| Mutation, systematic ROR | **100/120 = 83.3% raw**; **100/111 = 90.1%** excluding 9 equivalent mutants. First run: 95/120 | **Yes** | See section 3.2 |
| FSM transitions | 6/6, plus the new AI-gating decision table | **Yes** | |
| Defects | **Before:** 2 high + 2 low open. **After:** 0 open | **Yes, after fixing** | Section 3.1 |
| FR-6 reliability | 300 create/destroy cycles, 0 failures -> p_fail <= **1.0%** (95%, rule of three) | **Yes** (physics layer) | Plus S1/S2 in play |
| QA-1 threshold | 10 runs: mean 5.44 ms (95% CI +/- 0.68), p95 **12.00 ms** (+/- 3.95). **Worst-run p95 21.07 ms** (run 3), 20.73 ms (run 7). The 3-run result was p95 8.00 ms | **No** (2 of 10 runs fail) | Fails only when many enemies are aggroed in the open area (D6); section 3.3 |
| QA-1 confidence | +/- 3.95 ms on p95 from 10 runs; the tool estimates **510 runs** for +/- 0.5 ms (17 for the mean) | **No** | The spread is caused by the scenario, not by noise, so more runs aren't the answer; section 3.3 |
| QA-1 hardware | One 240 Hz dev PC | **No** | G4 |
| QA-2 download | **23.0 MB** | **Yes** | Heap use not measured |
| QR-1 learnability | Q1 median 4.5; T1 observed as quick (not timed); n = 2 | **Yes** (small sample) | Spawning facing a pickup teaches the goal |
| QR-2 feedback | Q3 median 3.5, Q4 2.5, Q5 5; 2/2 knew why the round ended; n = 2 | **No** | Low-timer and damage cues too weak (U4, U5) |

### 3.1 Defects: missed -> fixed -> re-measured

| ID | Severity | Fix | Evidence |
|---|---|---|---|
| D1 | Low | `Region.data` is `alignas(max_align_t)` and sizes are rounded up. Also added `malloc` NULL checks, now tested by fault injection | Alignment test over 8 sizes passes; R1 killed |
| D2 | Low | Requirement clarified: damage <= 0 is invalid and ignored | 2 tests pass; R2 killed |
| D3 | High | `gameOutcomeLatch` keeps the first result until restart. Enemies are also now idle once the round has ended (G3) | Latch tests pass; R3 and R4 killed. **S3 re-tested in play: stays "YOU WIN"** |
| D5 | High | `physicsStep` resets `stepsThisFrame` on every call | Passes against real Jolt, plus a new interpolation-alpha test |

When the fixes went in, the old expected-fail tests reported **XPASS** and failed the
build until they were promoted to normal tests. So the XPASS guard from LO2 stopped fixed
defects from staying listed as open.

### 3.2 What the systematic mutants showed

The first `--auto` run scored only **79.2%**, much lower than the hand-seeded 95.7%. That
confirms G8. My hand-picked mutants were biased towards faults my tests already
anticipated. The 25 survivors were classified as follows.

| Class | Count | Example | Action |
|---|---|---|---|
| **Real test gap** | 5 | `in.dy < HEIGHT` -> `!=` survived: tests probed only at or just below the guard, never far above it | **4 tests added** (player far above, far out of reach, negative HP, > 13 cigarettes). All 5 mutants now killed |
| **Equivalent under an invariant** | 9 | `p->cooldown <= 0` -> `== 0`: cooldown is clamped >= 0, so they can't differ. Others rely on HP >= 0, ammo/mags >= 0, `OUTCOME_NONE == 0`, `ENEMY_IDLE == 0`, and `i != n` in a counting loop | None. Correct only while the invariant holds, which the review should check (LO5) |
| **In code unit tests don't run** | 10 | `healthHudSystem` loop and alpha check | None. HUD drawing has no oracle (stubbed by design) |
| **Needs a sanitizer** | 1 | `i < it->count` -> `<=`: an out-of-bounds write the tests can't observe | G7: `make test-san` in CI |

### 3.3 Performance data and the 10-run procedure

In the first 3 runs (S6), the spike analysis (`--spikes`) showed that the **shadow pass**
took most of the time in every slow frame:
- 10-16 ms on the slowest frames, against a typical 0.1 ms.
- Its per-run median varies (0.10 / 2.39 / 0.96 ms).
- Slow frames cluster in short time windows (around 57 s in run 1, 20-23 s in run 2,
  around 51 s in run 3).

So frame cost depends on where the player is, and the route explains most of the
between-run variance.

Procedure used on the dev PC:
1. Write down one ~60 s route (spawn -> courtyard -> 3 pickups -> back) and follow it.
2. Run `FRAME_LOG=perf/route_N.csv ./bin/game.exe` for N = 1...10.
3. Run `python tools/frame_stats.py perf/route_*.csv --target-ci 0.5`.

**Result (S6b).** The 10 runs overturned the 3-run pass.
- In 8 runs p95 was 4.4-14.0 ms, but run 3 reached 21.07 ms and run 7 reached 20.73 ms
  (11.9% of frames over budget).
- In both failing runs many enemies were aggroed in the open area, and both playtesters
  reported the same drops.
- Over all 177,268 frames (after the 5 s skip), the 3,211 over-budget frames spend
  **15.5 ms in the shadow pass** (1.9 ms in normal frames), 4.0 ms in the world pass
  (0.7 ms) and 2.2 ms in CPU/unprofiled work (0.9 ms).
- So most of the cost of many animated enemies comes from drawing them into the shadow
  map. Work outside the render passes (AI, physics and the rest) adds only about 1.3 ms.
  This is defect D6.
- 6 runs have one ~900 ms frame, always in the last 2 s of the log, when the window is
  being closed. One frame per run doesn't change p95, so these frames are ignored.

**Consequences for the method:**
- The 3-run "pass" was wrong. Without the confidence target in section 2 there would have been
  no reason to repeat it.
- The between-run p95 SD (5.5 ms) tracks how many enemies were aggroed in each run, which
  a hand-played route doesn't control. That is why the estimate grows to 510 runs.
- The fix is to control that factor (debug-spawn a fixed number of enemies, e.g. 0, 5 and
  10, with G, and hold a fixed view), then measure each level separately. More
  uncontrolled runs won't narrow the interval.
- Run lengths of 63-123 s also show that the route wasn't followed strictly.

## 4. What it would take to reach the remaining targets (4.4)

| Gap | Action | Effort | Closes |
|---|---|---|---|
| D6 | Reduce shadow cost under enemy load: skip enemies beyond a distance in the shadow pass, use a lower-detail shadow mesh, or cap active chasers. Then re-measure | ~0.5-1 day (design decision) | QA-1 threshold |
| G4 | Re-measure QA-1 controlled by enemy count (0/5/10 enemies, fixed view, 5 runs each) | ~30 min | QA-1 confidence, per load level |
| G4 | Repeat on a min-spec laptop and in the browser build | ~1 h, needs hardware | QA-1 hardware |
| G7, G10 | Linux CI: unit tests, sanitizers and mutation on each push | Done in LO5 | Sanitizers; regression safety |
| U4, U5 | Low-timer cue (sound or pulsing bar), stronger hit flash, heal flash on pickup (U1), "hold to fire" hint (U2) | ~2-3 h | QR-2 |
| G9 | Repeat the playtest with 1-3 more people (T1 timed), after the U-fixes | ~1 h | QR-1/2 confidence |
| G1, G2 | Input abstraction + deterministic replay; ECS-level tests of `pistolSystem` / `collectorSystem`; scripted S1-S6 | ~2 days | Wiring faults, game-system coverage >= 70%, automated system tests. **Judged out of scope** for this project; the review in LO5 covers the call sites instead |

## 5. Portfolio draft: LO4 section

> **4.1 Gaps.** `docs/LO4-evaluation.md` lists ten gaps, each with its consequence and
> status. In a second round I closed the ones that were small enough:
> - G3: enemies gated to active play;
> - G5: game-system coverage measured with llvm-cov;
> - G6: out-of-memory paths tested by `malloc` fault injection;
> - G8: systematic mutation operators.
>
> The ECS wiring and system-test automation (G1/G2) are kept as justified limitations,
> partly covered by the LO5 review and scripted manual tests.
>
> **4.2 Targets.** Each target is set by risk and realism: 100% of feasible branches in the
> seams, >= 70% line coverage of game systems, mutation score >= 90% (hand-seeded and
> systematic), 6/6 FSM transitions, 0 open high-severity defects, restart failure <= 1%
> (95% bound), p95 <= 16.7 ms on min-spec hardware with a CI half-width <= 0.5 ms, and
> <= 40 MB download.
>
> **4.3 Achieved vs. target.**
> - **Defects:** all four fixed; the XFAIL tests turned XPASS and became regression tests.
> - **Coverage:** seams at 100% of feasible branches. `physics.c` at 65% lines, just under
>   the target; the misses are the ECS glue.
> - **Mutation:** hand-seeded 97.9%. The systematic set first scored 79.2%, exposing my
>   operator bias. After classifying 9 survivors as equivalent and adding 4 tests for real
>   gaps, it reaches 90.1%.
> - **Restart reliability:** <= 1% from 300 failure-free cycles.
> - **QA-1:** 3 runs suggested a pass (p95 8.0 ms). The 10-run repeat overturned it:
>   2 runs exceeded the budget (worst p95 21.07 ms) when many enemies were aggroed. Spike
>   analysis puts 15.5 ms of those frames in the shadow pass (D6), and both playtesters saw
>   the same drops.
> - The p95 spread comes from an uncontrolled factor (enemy count), so I propose
>   controlled per-load measurements rather than more runs.
> - **Usability (n = 2):** QR-1 met (Q1 median 4.5); QR-2 not met (low timer 2.5, damage
>   3.5). The playtest also found U1-U5 and the collider issue D7.
> - **D3:** re-tested in play; the win now stays.
>
> **4.4 Closing the gaps.** The remaining actions are prioritised with effort estimates:
> - D6: reduce shadow cost under enemy load, then re-measure per load level;
> - stronger timer and damage cues, then a re-playtest with more people;
> - min-spec and browser runs;
> - CI with sanitizers (LO5);
> - (out of scope) an input/replay harness for automated system tests.
