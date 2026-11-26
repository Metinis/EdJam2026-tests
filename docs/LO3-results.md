# LO3: Testing Techniques, Adequacy, Results and Evaluation

This document reports what was tested against the plan in
[LO2-test-plan.md](LO2-test-plan.md), using the requirements in
[LO1-requirements.md](LO1-requirements.md). Every number here comes from these commands,
run from the repo root:

| Command | What it runs | Needs |
|---|---|---|
| `make test` | 8 unit suites, 78 tests at LO3 (now 9 suites, 90 tests after LO4) | a C compiler only |
| `make test-integration` | physics wrapper + real Jolt engine (9 tests at LO3, now 13) | `make libs` |
| `make coverage` | the unit suites under gcov -> `bin/coverage.txt` ([snapshot](coverage.txt)) | gcc |
| `make mutation` | 42 seeded faults at LO3 (now 47, gated at >= 90% in CI) -> `bin/mutation.txt` ([snapshot](mutation.txt)) | Python 3 |

## 1. Range of techniques: planned vs. implemented (3.1)

| Technique | Why it fits here | Applied to | Planned in LO2? | Status |
|---|---|---|---|---|
| **Equivalence partitioning + boundary values** | Rules are numeric thresholds and clamps, where off-by-one and `>`/`>=` faults live | FR-1 health, FR-3 stages, FR-5 timer expiry, FR-7 guards, FR-4 reach | Yes | Done |
| **Decision table** | The pistol's behaviour depends on combinations of 6 conditions | FR-2 (11 rules) | Yes | Done |
| **State-transition testing** | Enemy behaviour is an explicit FSM; transition coverage is a natural adequacy measure | FR-7 (6/6 transitions, self-loops, a full sequence) | Yes (integration) | Done at **unit** level via the `enemy_fsm.c` seam; cheaper and deterministic |
| **Property-based / randomised (fixed seed)** | The input space is large; invariants are easier to state than examples | FR-9 (500 random sizes), FR-3 monotonicity sweep, FR-2 ammo conservation (100 k frames) | Partly | Done |
| **Scenario / negative testing** | Safety is about forbidden sequences | FR-5 "win, then hit" | Yes | Unit: done (XFAIL). System: checklist section 4 |
| **Static data checks** | The level is data pasted from a debug tool | FR-8 | Yes | Done |
| **Integration testing with the real engine** | Pickups and hits rely on Jolt raycasts and stepping, which mocks can't show | FR-4 reach, FR-10 spikes, FR-6 repeated create/destroy | Yes | **Done**, and found a defect (D5) |
| **Timing tests with injected dt** | Frame-rate independence can't be checked by playing | QA-4 at 30/60/144/240 FPS | Yes | Done |
| **Mutation analysis** (fault-based) | Coverage shows code ran; mutants show whether tests would *notice* a fault | All 8 unit-tested files | No: added as an adequacy criterion | Done |
| **Systematic mutation (ROR)** *(LO4)* | Removes the bias of hand-picked operators: every relational operator is replaced by each alternative | 7 unit-tested files, 120 mutants | No: added in LO4 (gap G8) | Done: 90.1% excluding equivalent mutants |
| **Fault injection** *(LO4)* | `malloc` failure can't be produced on demand otherwise | FR-9 OOM paths via `-Wl,--wrap=malloc` | No: added in LO4 (gap G6) | Done |
| **Manual system tests** | The whole loop (input -> ECS -> render -> restart) has no automated oracle | FR-5, FR-6, QA-4 | Yes | Checklist section 4 |
| **Performance measurement** | QA-1 is a statistical property of frame times | QA-1 | Yes | Instrumented; 3 runs (S6), then 10 runs in LO4 (S6b): section 4 |
| **Exploratory playtesting** | QR-1/2 usability | QR-* | Yes | Done in LO4 with 2 players: think-aloud and questionnaire ([playtest-protocol.md](playtest-protocol.md)) |

**Differences from the plan:**
- FR-4 and FR-7 moved down a level. Each got a pure seam (`collector_logic.c`,
  `enemy_fsm.c`), so their *rules* are now unit tested. The engine-dependent half of FR-4
  (raycast reach) is integration tested.
- Mutation analysis was added because structural coverage alone couldn't tell strong tests
  from weak ones: several seams were already at 100% branch coverage.

## 2. Adequacy criteria (3.2)

| Criterion | Applies to | Why it relates to the requirement | Target |
|---|---|---|---|
| **Requirement coverage** | All FR/QA | Each requirement must be exercised by at least one test, or explicitly deferred | All FRs except deferred ones |
| **Boundary coverage** | EP/BVA suites | Each threshold in the requirements is tested at value - eps, value and value + eps (eps = a tiny step) | Every boundary |
| **Decision-table rule coverage** | FR-2 | Every combination that changes behaviour has a row | 11/11 rules |
| **Transition coverage** | FR-7 | Every FSM edge fires at least once; self-loops checked | 6/6 transitions |
| **Line + branch coverage** (gcov) | Unit-tested files | Code that never runs can't be judged by any oracle. Infeasible branches are excluded with a justification | 100% of *feasible* branches in the seams |
| **Mutation score** | Unit-tested files | Measures whether the oracles *detect* typical faults (relational flips, deleted statements, wrong constants). Equivalent mutants are excluded | >= 90% |
| **Defect yield** | Whole process | Defects found per technique: which techniques earn their cost | Reported, no target |

## 3. Results (3.3)

The tables in section 3.1 and section 3.2 show the state at the end of LO3. After LO4, 90 unit tests and
13 integration tests pass with no XFAILs left, and the hand-seeded mutation score is
46/47 (see [LO4-evaluation.md](LO4-evaluation.md) section 3).

### 3.1 Test runs

| Suite | Level | Technique | Pass | XFAIL (known defect) |
|---|---|---|---|---|
| `test_arena` | Unit | BVA, randomised | 8 | 1 (D1) |
| `test_health` | Unit + flecs | EP/BVA | 10 | 1 (D2) |
| `test_withdrawal` | Unit | BVA, property | 7 | 0 |
| `test_pistol` | Unit | Decision table, property, timing | 14 | 0 |
| `test_game_outcome` | Unit | Decision table, scenario | 5 | 1 (D3) |
| `test_map_layout` | Unit (data) | Static checks | 5 | 0 |
| `test_collector` | Unit | EP/BVA | 9 | 0 |
| `test_enemy_fsm` | Unit | State transition, BVA | 17 | 0 |
| `test_physics` | **Integration (Jolt)** | BVA, stress, repetition | 8 | 1 (D5) |
| **Total** | | | **83** | **4** |

### 3.2 Coverage and mutation (unit-tested files)

| File | Lines | Branches taken | Mutants killed | Notes |
|---|---|---|---|---|
| `weapons/pistol_logic.c` | 100% | 100% | 10/11 | Survivor P10 is equivalent (below) |
| `enemy/enemy_fsm.c` | 94.1% | 95.0% | 8/8 | Uncovered: the `return s;` after an exhaustive `switch` (unreachable) |
| `player/collector_logic.c` | 100% | 100% | 5/5 | |
| `player/withdrawal_stage.c` | 100% | 100% | 4/4 | |
| `core/outcome.c` | 100% | 100% | 4/4 | |
| `core/map_spawns.c` | 100% | 100% | - | Data only |
| `memory/arena.c` | 100% | 85.7% | 5/5 | The 2 untaken branches are infeasible (LO2 section 6) |
| `character/health.c` | 45.7% | 58.3% | 5/5 | Uncovered code is the stubbed HUD drawing |
| **Total** | | | **41/42 = 97.6%** (first run: 40/42 = 95.2%) | |

### 3.3 Defects found (yield)

| ID | Defect | Found by | Level | Status |
|---|---|---|---|---|
| D1 | `arena_alloc` returns misaligned pointers after odd-sized allocations (UB for any type larger than a byte) | Unit, property/BVA | Unit | Open at LO3 (XFAIL). **Fixed in LO4** |
| D2 | `healthDamage` with negative damage heals past `maxHealth` | Unit, EP (invalid partition) | Unit | Open at LO3 (requirement gap). **Fixed in LO4**: damage <= 0 ignored |
| D3 | The game outcome is re-evaluated every frame and death is checked first, so a win can turn into "YOU DIED" | Inspection (LO1), then unit scenario, then system test S3 | Unit + system | Confirmed in play (S3). **Fixed in LO4** (outcome latched) |
| D4 | The profiler section tables missed `PASS_VIEWMODEL`, so the F2 report passed `NULL` to `%s` | Instrumentation smoke run | System | **Fixed** (LO2) |
| D5 | `physicsGetStepsThisFrame` is never reset, so after the first step every frame looks like a step frame. The render interpolation in `updatePhysicsECS` collapses above 60 FPS (likely visible as jitter on the 240 Hz test machine) | Integration test with Jolt | Integration | Open at LO3 (XFAIL). **Fixed in LO4** |
| - | Test gap: an exact-fit allocation could open a new region unnoticed | Mutation (A1 survived) | - | **Test added**; A1 now killed |
| D6 | Frame time exceeds the 16.7 ms budget when many enemies are aggroed in the open area. Over-budget frames spend 15.5 ms in the shadow pass (1.9 ms in normal frames), 4.0 ms in the world pass (0.7 ms normally) and 2.2 ms on CPU/unprofiled work (0.9 ms normally). The cost of the animated enemies is dominated by rendering them into the shadow map. Code review found the cause (LO5 R1): each enemy is CPU-skinned once per shadow cascade (4) plus once for the world | 10 performance runs (S6b) plus both playtesters; cause by inspection | System | **Open.** QA-1 not met; fix proposed (LO4 section 4, LO5 R1) |
| D7 | Mesh colliders don't match the visible geometry on some edges | Playtest (both players) | System | Open, minor. Not reproduced with exact locations |
| U1 | Players didn't notice that a pickup also heals them | Playtest | System (usability) | Open: needs a heal cue |
| U2 | Players tapped the pistol and didn't discover that holding fires automatically | Playtest | System (usability) | Open: needs a hint |
| U3 | Bunny-hopping (an intended movement feature) was discovered late | Playtest | System (usability) | Open: design decision |
| U4 | Low-timer warning often missed (Q4 median 2.5) | Playtest questionnaire | System (usability) | **QR-2 fails**; open |
| U5 | Damage feedback only moderately noticed (Q3 median 3.5) | Playtest questionnaire | System (usability) | **QR-2 fails**; open |

**Yield by technique:**

| Technique | Tests | Defects found |
|---|---|---|
| Integration with Jolt | 9 | 1 |
| Instrumentation smoke run | 1 | 1 |
| Unit tests (all unit-level techniques) | 78 | 2 (D1, D2), plus confirmed D3 (found by inspection) |
| Mutation | - | 1 test-suite gap |

Per defect, the cheapest techniques were the ones run against the real engine and the
real game. The pure unit tests found 2 new defects in 78 tests; their main value is
regression safety for the rules.

## 4. System-level checks (manual)

Run `make MSYSTEM=UCRT64 && bin/game`. Debug keys: **H** spawns a cigarette where you aim,
**G** spawns an enemy, **F1** opens the panel (AI off / timer pause).

| # | Req | Steps | Expected | Actual | Result |
|---|---|---|---|---|---|
| S1 | FR-6 | Collect 13 cigarettes (H + E), wait for the end screen | "YOU WIN", then a restart at 100 HP, 0/13, full timer | Win screen shown, game restarted at 100 HP, 0/13, full timer | Pass |
| S2 | FR-6 | Let an enemy kill you | "YOU DIED", then a restart in about 3 s at 100 HP, 0/13 | Death screen shown, restart after ~3 s at 100 HP, 0/13 | Pass |
| S3 | FR-5 | Spawn 2 enemies next to you (G), then collect the 13th cigarette while they attack | Should stay "YOU WIN" (D3 predicts it flips to "YOU DIED") | Result flipped from "YOU WIN" to "YOU DIED" when an enemy hit landed after the 13th pickup | **Fail: D3 confirmed at system level** |
| S4 | FR-5 | Watch the timer bar during the intro title and while the smoking animation plays | Bar does not move | Timer bar did not move during the intro or while smoking | Pass |
| S5 | QA-4 | Hold fire on a full magazine and time it | 13 shots in about 2.6 s, then auto-reload | Fire rate and auto-reload as expected | Pass |
| S6 | QA-1 | `FRAME_LOG=perf/runN.csv bin/game`, the same 60 s route, 3 times; summarise with `python tools/frame_stats.py perf/run*.csv` | Mean <= 16.7 ms and p95 <= 16.7 ms in every run | 3 runs (75 s, 38 s, 104 s; 44,530 frames after a 5 s skip). Mean 4.99 ms (95% CI +/- 0.93), p95 8.00 ms (95% CI +/- 1.62); worst run p95 8.67 ms, max frame 26.4 ms (1 frame over budget, 0.01%) | Pass (on the 240 Hz dev machine) |
| S3 re-test *(LO4)* | FR-5 | As in S3, after the D3 fix | Stays "YOU WIN" | Stayed "YOU WIN" while enemies kept attacking | **Pass: D3 fixed at system level** |
| S6b *(LO4)* | QA-1 | As in S6, 10 runs (`perf/route_1..10.csv`); `frame_stats.py perf/route_*.csv --target-ci 0.5 --spikes 6` | Mean <= 16.7 ms and p95 <= 16.7 ms in every run | 10 runs, 63-123 s each. Mean 5.44 ms (95% CI +/- 0.68), p95 12.00 ms (95% CI +/- 3.95). **Run 3 p95 21.07 ms and run 7 p95 20.73 ms (11.9% of frames over budget)**, both in runs where many enemies were aggroed in the open area. Other runs had p95 4.4-14.0 ms | **Fail (D6)** |

## 5. Evaluation of the results (3.4)

Written at the end of LO3. Later changes are marked as LO4 updates.

- **The rule logic is strongly tested.**
  - All seams reach 100% of feasible branches.
  - Mutation analysis kills 41 of 42 seeded faults.
  - The one survivor (P10, "cooldown not clamped at 0") is an **equivalent mutant**. The
    cooldown is only ever compared with `<= 0`, so a negative value behaves exactly like 0,
    and no test *could* kill it without testing an implementation detail.
  - This is stronger evidence than coverage alone. Before mutation, `arena.c` showed 100%
    line coverage while mutant A1 still survived.
- **Coverage and mutation results only cover the seams, not the wiring.** These numbers
  are for the extracted functions. The systems that call them (`pistolSystem`,
  `collectorSystem`, `updateAI`) are covered only by the system checklist and by review
  (LO5). A fault such as passing the wrong flag into `pistolTick` would not be caught by
  any automated test.
- **The integration level paid off.** Only 9 tests ran against the real engine, yet they
  found D5, which no unit test could reveal because it lives in state that persists across
  calls. This argues for more integration tests (e.g. `collectorSystem` with stubbed
  input) over more unit tests.
- **Known defects stay visible.** At LO3 the four open defects were XFAIL tests,
  so they were documented and ran on every build. Fixing one turns its test into XPASS,
  which fails the build until the XFAIL marker is removed, so the record stays accurate.
- **How the tests evolved:**
  - LO1: 2 suites, 19 tests.
  - LO2: 6 suites, plus seams.
  - LO3: 9 suites, 87 tests. Integration and mutation were added, and a test was added in
    response to a surviving mutant.
  - Code changed alongside: 6 seams extracted and 1 defect fixed (D4).
- **Weaknesses:**
  - **QA-1 evidence is limited.** S6 met the target with a lot of headroom (p95 8.0 ms against a 16.7 ms budget). But:
    - The runs were different lengths (38-104 s instead of 60 s) and followed a manually played route, so the CI is wide (+/- 1.62 ms on p95).
    - It was one machine with a 240 Hz display.
    - Gameplay cost about 0.8 ms per frame more than the idle smoke run (4.99 vs 4.18 ms mean). The single 26.4 ms spike in run 2 was not investigated.
    - The results say nothing about the modest hardware or browser (web build) that the web-player stakeholder uses.
  - The system level is manual and small (section 4).
  - QA-1 had only 3 runs at this point. **Update (LO4):** the 10-run repeat (S6b) overturned the 3-run "pass". With many aggroed enemies, p95 reaches about 21 ms (D6). The first three runs hadn't covered that load.
  - Usability (QR-*) was not tested at LO3. **Update (LO4):** a 2-player playtest supports QR-1 but fails QR-2 (U4, U5); see [playtest-protocol.md](playtest-protocol.md).
  - The mutation operators were written by hand. That makes them cheap, but the operator
    set reflects my own expectation of likely faults.
  - D5's player-visible effect (jitter at high refresh rates) is inferred from the code
    path, not yet observed.

## 6. Portfolio draft: LO3 section

> **3.1 Range of techniques.** I applied ten techniques, each matched to the shape of the
> requirement:
> - EP/BVA on thresholds and clamps (health, withdrawal stages, timer expiry, enemy guards,
>   pickup reach);
> - a decision table for the pistol;
> - state-transition testing of the enemy FSM;
> - fixed-seed randomised and property tests (allocator, monotonicity, ammo conservation);
> - static data checks on the level;
> - a scenario test for the win/death safety rule;
> - injected-dt timing tests;
> - integration tests against the real Jolt engine;
> - mutation analysis;
> - a manual system checklist.
>
> Compared with the plan, FR-4 and FR-7 were moved to unit level through new seams, and
> mutation analysis was added (`docs/LO3-results.md` section 1).
>
> **3.2 Evaluation criteria.** Each technique has its own adequacy criterion: every
> boundary at +/- eps, every decision-table rule, 6/6 FSM transitions, 100% of feasible
> branches (with the infeasible ones justified), a mutation score of at least 90%,
> requirement coverage, and defect yield per technique.
>
> **3.3 Results.** 87 tests run (83 pass, and 4 are expected failures documenting open
> defects). The seams reach 100% feasible branch coverage, and mutation kills 41 of 42
> faults. Five defects were found: misaligned allocations; negative damage healing; a win
> turning into a death; a NULL profiler label (fixed); and a physics step counter that is
> never reset, which breaks render interpolation above 60 FPS.
>
> **3.4 Evaluation.** Mutation analysis exposed a test gap that 100% line coverage did not
> (a test was added, raising the score from 95.2% to 97.6%), and the one survivor is shown
> to be equivalent. Integration tests had the best yield (1 defect in 9 tests) because
> they exercise state that persists across calls. The main remaining weakness is that the
> system wiring around the seams is checked only manually.
