# LO3: Testing Techniques, Adequacy, Results and Evaluation

> **IDs:** QA-1 frame time (p95 <= 16.7 ms), QA-2 download size, QA-3 portability, QA-4 fire rate, QR-1 easy to learn, QR-2 clear feedback. All IDs (FR, G, D, U, S, R, C): [README.md](README.md#id-key).

This document reports what was tested against the plan in
[LO2-test-plan.md](LO2-test-plan.md), using the requirements in
[LO1-requirements.md](LO1-requirements.md). Every number comes from the `make` commands
listed in [README.md](README.md). At LO3 there were 8 unit suites (78 tests), 9 Jolt
integration tests and 42 planted bugs (mutants); after LO4 there are 91 unit tests, 16
integration tests and 47 mutants.

## 1. Range of techniques: planned vs. implemented (3.1)

| Technique | Why it fits here | Applied to | Planned in LO2? | Status |
|---|---|---|---|---|
| **Input groups (normal, edge, invalid) + boundary values** | The rules are number limits, where off-by-one and `>` vs `>=` bugs happen | [FR-1](LO1-requirements.md#fr-1) health, [FR-3](LO1-requirements.md#fr-3) stages, [FR-5](LO1-requirements.md#fr-5) timer expiry, [FR-7](LO1-requirements.md#fr-7) guards, [FR-4](LO1-requirements.md#fr-4) reach | Yes | Done |
| **Decision table** | The pistol's behaviour depends on combinations of 6 conditions | [FR-2](LO1-requirements.md#fr-2) (11 rules) | Yes | Done |
| **State-transition testing** | Enemy behaviour is a state machine written out in code, so it is easy to check that every transition is tested | [FR-7](LO1-requirements.md#fr-7) (6/6 transitions, self-loops, a full sequence) | Yes (integration) | Done at **unit** level via the [`enemy_fsm.c`](../src/game/enemy/enemy_fsm.c) seam: cheaper, and gives the same result every run |
| **Property-based / randomised (fixed seed)** | There are too many inputs to list; one rule that must always hold is easier to write than many examples | [FR-9](LO1-requirements.md#fr-9) (500 random sizes), [FR-3](LO1-requirements.md#fr-3) "stage never gets milder" sweep, [FR-2](LO1-requirements.md#fr-2) ammo conservation (10 minutes of held fire) | Partly | Done |
| **Scenario / negative testing** | Safety is about things that must never happen | [FR-5](LO1-requirements.md#fr-5) "win, then hit" | Yes | Unit: done (XFAIL). System: checklist section 4 |
| **Static data checks** | The level is data pasted from a debug tool | [FR-8](LO1-requirements.md#fr-8) | Yes | Done |
| **Integration testing with the real engine** | Pickups and hits rely on Jolt raycasts and stepping, which fake versions can't show | [FR-4](LO1-requirements.md#fr-4) reach, [FR-10](LO1-requirements.md#fr-10) spikes, [FR-6](LO1-requirements.md#fr-6) repeated create/destroy | Yes | **Done**, and found a defect ([D5](#d5): a physics step counter was never reset) |
| **Timing tests with injected dt** | Frame-rate independence can't be checked by playing | [QA-4](LO1-requirements.md#qa-4) at 30/60/144/240 FPS | Yes | Done |
| **Mutation testing** (small bugs planted on purpose) | Coverage shows code ran; planted bugs (mutants) show whether the tests would *notice* a fault | The 7 unit-tested code files (not the data-only spawn table) | No: added as an adequacy criterion | Done |
| **Systematic mutation (every comparison swapped)** *(LO4)* | My own mutants only had faults I expected; this tries every possible swap of <, <=, >, >=, == and != | 7 unit-tested files, 120 mutants | No: added in LO4 (gap [G8](LO4-evaluation.md#g8)) | Done: 90.2% excluding equivalent mutants |
| **Fault injection** *(LO4)* | `malloc` failure can't be produced on demand otherwise | [FR-9](LO1-requirements.md#fr-9) out-of-memory paths via `-Wl,--wrap=malloc` | No: added in LO4 (gap [G6](LO4-evaluation.md#g6)) | Done |
| **Manual system tests** | The whole loop (input -> ECS -> render -> restart) has no automatic way to check the right answer | [FR-5](LO1-requirements.md#fr-5), [FR-6](LO1-requirements.md#fr-6), [QA-4](LO1-requirements.md#qa-4) | Yes | Checklist section 4 |
| **Performance measurement** | Frame times vary, so [QA-1](LO1-requirements.md#qa-1) needs statistics over many frames and runs | [QA-1](LO1-requirements.md#qa-1) | Yes | Instrumented; 3 runs ([S6](#s6)), then 10 runs in LO4 ([S6b](#s6b)): section 4 |
| **Exploratory playtesting** | [QR-1](LO1-requirements.md#qr-1)/2 usability | QR-* | Yes | Done in LO4 with 2 players: think-aloud and questionnaire ([playtest-protocol.md](playtest-protocol.md)) |

**Differences from the plan:**
- [FR-4](LO1-requirements.md#fr-4) and [FR-7](LO1-requirements.md#fr-7) moved down a level. Each got a pure seam ([`collector_logic.c`](../src/game/player/collector_logic.c),
  [`enemy_fsm.c`](../src/game/enemy/enemy_fsm.c)), so their *rules* are now unit tested. The engine-dependent half of [FR-4](LO1-requirements.md#fr-4)
  (raycast reach) is integration tested.
- Mutation testing was added because coverage alone couldn't tell strong tests from weak
  ones: several seams were already at 100% branch coverage, which only shows the code ran.

## 2. Adequacy criteria (3.2)

| Criterion | Applies to | Why it relates to the requirement | Target |
|---|---|---|---|
| **Requirement coverage** | All FR/QA | Each requirement must be tested by at least one test, or clearly marked as put off | All FRs except deferred ones |
| **Boundary coverage** | Boundary-value suites | Each threshold in the requirements is tested at just below, on and just above the value | Every boundary |
| **Decision-table rule coverage** | [FR-2](LO1-requirements.md#fr-2) | Every combination that changes behaviour has a row | 11/11 rules |
| **Transition coverage** | [FR-7](LO1-requirements.md#fr-7) | Every state-machine edge fires at least once; self-loops checked | 6/6 transitions |
| **Line + branch coverage** (gcov) | Unit-tested files | Code that never runs can't be checked by any test. Infeasible branches are left out, with a reason | 100% of *feasible* branches in the seams |
| **Mutation score** | Unit-tested files | Measures whether the tests *notice* typical small bugs (a `<` swapped for `<=`, a deleted line, a wrong number). Equivalent mutants are left out | >= 90% |
| **Defect yield** | Whole process | Bugs found per technique: which techniques are worth their cost | Reported, no target |

## 3. Results (3.3)

The tables in section 3.1 and section 3.2 show the state at the end of LO3. After LO4, 91 unit tests and
16 integration tests pass with no XFAILs left, and the hand-picked mutation score is
46/47 (see [LO4-evaluation.md](LO4-evaluation.md) section 3).

### 3.1 Test runs

| Suite | Level | Technique | Pass | XFAIL (known defect) |
|---|---|---|---|---|
| `test_arena` | Unit | Boundary values, randomised | 8 | 1 ([D1](#d1)) |
| `test_health` | Unit + flecs | Normal, edge and invalid values | 10 | 1 ([D2](#d2)) |
| `test_withdrawal` | Unit | Boundary values, property | 7 | 0 |
| `test_pistol` | Unit | Decision table, property, timing | 14 | 0 |
| `test_game_outcome` | Unit | Decision table, scenario | 5 | 1 ([D3](#d3)) |
| `test_map_layout` | Unit (data) | Static checks | 5 | 0 |
| `test_collector` | Unit | Normal, edge and invalid values | 9 | 0 |
| `test_enemy_fsm` | Unit | State transition, boundary values | 17 | 0 |
| `test_physics` | **Integration (Jolt)** | Boundary values, stress, repetition | 8 | 1 ([D5](#d5)) |
| **Total** | | | **83** | **4** |

### 3.2 Coverage and mutation (unit-tested files)

| File | Lines | Branches taken | Mutants killed | Notes |
|---|---|---|---|---|
| [`weapons/pistol_logic.c`](../src/game/weapons/pistol_logic.c) | 100% | 100% | 10/11 | Survivor P10 is equivalent (below) |
| [`enemy/enemy_fsm.c`](../src/game/enemy/enemy_fsm.c) | 94.1% | 95.0% | 8/8 | Uncovered: a `return` line that can never run |
| [`player/collector_logic.c`](../src/game/player/collector_logic.c) | 100% | 100% | 5/5 | |
| [`player/withdrawal_stage.c`](../src/game/player/withdrawal_stage.c) | 100% | 100% | 4/4 | |
| [`core/outcome.c`](../src/game/core/outcome.c) | 100% | 100% | 4/4 | |
| [`core/map_spawns.c`](../src/game/core/map_spawns.c) | 100% | 100% | - | Data only |
| [`memory/arena.c`](../src/memory/arena.c) | 100% | 85.7% | 5/5 | 2 untaken branches are infeasible (LO2 sec. 6) |
| [`character/health.c`](../src/game/character/health.c) | 45.7% | 58.3% | 5/5 | Uncovered code is HUD drawing, which runs in the game but is not tested |
| **Total** | | | **41/42 = 97.6%** (first run: 40/42 = 95.2%) | |

### 3.3 Defects found (yield)

| ID | Defect | Found by | Level | Status |
|---|---|---|---|---|
| <a id="d1"></a>D1 | `arena_alloc` returns memory that isn't lined up correctly after odd-sized blocks (undefined behaviour in C for any type larger than a byte) | Unit, property/boundary values | Unit | Open at LO3 (XFAIL). **Fixed in LO4** |
| <a id="d2"></a>D2 | `healthDamage` with negative damage heals past `maxHealth` | Unit, invalid value | Unit | Open at LO3 (requirement gap). **Fixed in LO4**: damage <= 0 ignored |
| <a id="d3"></a>D3 | The game outcome is re-evaluated every frame and death is checked first, so a win can turn into "YOU DIED" | Inspection (LO1), then unit scenario, then system test [S3](#s3) | Unit + system | Confirmed in play ([S3](#s3)). **Fixed in LO4** (outcome latched) |
| <a id="d4"></a>D4 | The profiler's list of render passes was missing one (`PASS_VIEWMODEL`), so the F2 report printed a missing name (`NULL`) | Instrumentation smoke run | System | **Fixed** (LO2) |
| <a id="d5"></a>D5 | `physicsGetStepsThisFrame` was never reset, so after the first physics step every frame looked like a step frame. The smoothing between physics steps then breaks above 60 FPS (likely jitter on the 240 Hz test machine) | Integration test with Jolt | Integration | Open at LO3 (XFAIL). **Fixed in LO4** |
| - | Test gap: no test checked that a block exactly filling the space left reuses the current memory region | Mutation (A1 survived) | - | **Test added**; A1 now killed |
| <a id="d6"></a>D6 | Frame time exceeds the 16.7 ms budget when many enemies chase the player in the open area; most of the extra time is in the shadow pass (numbers in LO4 sec. 3.3, cause in LO5 [R1](LO5-review-ci.md#r1)) | 10 performance runs ([S6b](#s6b)) plus both playtesters; cause by inspection | System | **Open.** [QA-1](LO1-requirements.md#qa-1) not met; fix proposed (LO4 sec. 4) |
| <a id="d7"></a>D7 | The invisible collision shapes don't match the visible walls on some edges | Playtest (both players) | System | Open, minor. Not reproduced with exact locations |
| <a id="d8"></a>D8 | The game only compiled with clang 21 or newer: `smoking.c` and `pistol.c` included `raymath.h` before `raylib.h`, so the vector and matrix types were defined twice. Newer clang accepts that under C23; clang 18 (Ubuntu 24.04) and emscripten 3.1.74 don't | CI game build jobs (LO5), on their first run | System (build) | **Fixed**: `raylib.h` is included first |
| <a id="u1"></a>U1 | Players didn't notice that a pickup also heals them | Playtest | System (usability) | Open: needs a heal cue |
| <a id="u2"></a>U2 | Players tapped the pistol and didn't discover that holding fires automatically | Playtest | System (usability) | Open: needs a hint |
| <a id="u3"></a>U3 | Bunny-hopping (jumping repeatedly to move faster, an intended feature) was discovered late | Playtest | System (usability) | Open: design decision |
| <a id="u4"></a>U4 | Low-timer warning often missed (question Q4 scored 2.5 out of 5) | Playtest questionnaire | System (usability) | **[QR-2](LO1-requirements.md#qr-2) fails**; open |
| <a id="u5"></a>U5 | Damage feedback only moderately noticed (question Q3 scored 3.5 out of 5) | Playtest questionnaire | System (usability) | **[QR-2](LO1-requirements.md#qr-2) fails**; open |

**Bugs found per technique (yield):**

| Technique | Tests | Defects found |
|---|---|---|
| Integration with Jolt | 9 | 1 |
| Instrumentation smoke run | 1 | 1 |
| Unit tests (all unit-level techniques) | 78 | 2 ([D1](#d1), [D2](#d2)), plus confirmed [D3](#d3) (found by inspection) |
| Mutation | - | 1 test-suite gap |
| CI game builds (Linux, web) | 2 jobs | 1 ([D8](#d8)) |

For each bug found, the cheapest techniques were the ones that used the real engine and the
real game. The unit tests found 2 new bugs in 78 tests; their main value is as regression tests
for the rules.

## 4. System-level checks (manual)

Run `make run` (Windows: in an MSYS2 UCRT64 shell). Debug keys: **H** spawns a cigarette where you aim,
**G** spawns an enemy, **F1** opens the panel (AI off / timer pause).

| # | Req | Steps | Expected | Actual | Result |
|---|---|---|---|---|---|
| <a id="s1"></a>S1 | [FR-6](LO1-requirements.md#fr-6) | Collect 13 cigarettes (H + E), wait for the end screen | "YOU WIN", then a restart at 100 HP, 0/13, full timer | Win screen shown, game restarted at 100 HP, 0/13, full timer | Pass |
| <a id="s2"></a>S2 | [FR-6](LO1-requirements.md#fr-6) | Let an enemy kill you | "YOU DIED", then a restart in about 3 s at 100 HP, 0/13 | Death screen shown, restart after ~3 s at 100 HP, 0/13 | Pass |
| <a id="s3"></a>S3 | [FR-5](LO1-requirements.md#fr-5) | Spawn 2 enemies next to you (G), then collect the 13th cigarette while they attack | Should stay "YOU WIN" ([D3](#d3) predicts it flips to "YOU DIED") | Result flipped from "YOU WIN" to "YOU DIED" when an enemy hit landed after the 13th pickup | **Fail: [D3](#d3) confirmed at system level** |
| <a id="s4"></a>S4 | [FR-5](LO1-requirements.md#fr-5) | Watch the timer bar during the intro title and while the smoking animation plays | Bar does not move | Timer bar did not move during the intro or while smoking | Pass |
| <a id="s5"></a>S5 | [QA-4](LO1-requirements.md#qa-4) | Hold fire on a full magazine and time it | 13 shots about 0.2 s apart (about 2.4 s in total), then auto-reload | Fire rate and auto-reload as expected | Pass |
| <a id="s6"></a>S6 | [QA-1](LO1-requirements.md#qa-1) | `FRAME_LOG=perf/runN.csv bin/game`, the same 60 s route, 3 times; summarise with `python tools/frame_stats.py perf/run*.csv` | Mean <= 16.7 ms and p95 <= 16.7 ms in every run | 3 runs (75 s, 38 s, 104 s; 44,530 frames after a 5 s skip). Mean 4.99 ms (95% CI +/- 0.93), p95 8.00 ms (95% CI +/- 1.62); worst run p95 8.67 ms, max frame 26.4 ms (1 frame over budget, 0.01%) | Pass (on the reference PC, LO1 QA-1) |
| [S3](#s3) re-test *(LO4)* | [FR-5](LO1-requirements.md#fr-5) | As in [S3](#s3), after the [D3](#d3) fix | Stays "YOU WIN" | Stayed "YOU WIN" while enemies kept attacking | **Pass: [D3](#d3) fixed at system level** |
| <a id="s6b"></a>S6b *(LO4)* | [QA-1](LO1-requirements.md#qa-1) | As in [S6](#s6), 10 runs (`perf/route_1..10.csv`); `frame_stats.py perf/route_*.csv --spikes 6` | Mean <= 16.7 ms and p95 <= 16.7 ms in every run | 10 runs: **2 of 10 fail** (worst p95 21.07 ms). Mean p95 12.00 ms; the t-interval on it (+/- 3.95) is not reliable, see LO4 sec. 3.3 | **Fail ([D6](#d6))** |

## 5. Evaluation of the results (3.4)

Written at the end of LO3. The last weaknesses below also say what LO4 found.

- **The rule logic is strongly tested.**
  - All seams reach 100% of feasible branches.
  - Mutation testing catches 41 of 42 hand-picked mutants.
  - The one survivor (P10, "cooldown not clamped at 0") is an **equivalent mutant**. The
    cooldown is only ever compared with `<= 0`, so a negative value behaves exactly like 0,
    and no test could catch it without checking how the code works inside.
  - Before mutation testing, [`arena.c`](../src/memory/arena.c) showed 100%
    line coverage while mutant A1 still survived.
- **Coverage and mutation results only cover the seams.** These numbers are for the
  moved-out functions. The systems that call them (`pistolSystem`, `collectorSystem`,
  `updateAI`) are covered only by the manual checks and by review (LO5). A bug such as
  passing the wrong flag into `pistolTick` would not be caught by any automated test.
- **The integration level paid off.** Only 9 tests ran against the real engine, yet they
  found [D5](#d5), which no unit test could reveal because the bug only shows when the function is
  called several times in a row. This argues for more integration tests (e.g. `collectorSystem` with fake
  input) rather than more unit tests.
- **Known defects stay visible.** At LO3 the four open defects were XFAIL tests,
  so they were documented and ran on every build. Fixing one turns its test into XPASS,
  which fails the build until the XFAIL marker is removed, so the record stays accurate.
- **Weaknesses:**
  - **[QA-1](LO1-requirements.md#qa-1) evidence is weak.** [S6](#s6) passed (p95 8.0 ms) but from only 3 hand-played runs of
    different lengths (38-104 s) on one 240 Hz machine, so the 95% confidence interval is wide (+/- 1.62 ms) and
    says nothing about low-end PCs or the browser. In LO4, 10 runs ([S6b](#s6b)) overturned this
    pass ([D6](#d6)): the first 3 runs never had many enemies chasing the player.
  - The system level is manual and small (section 4).
  - Usability (QR-*) was not tested at LO3. In LO4, a 2-player playtest partly showed [QR-1](LO1-requirements.md#qr-1) (T1 not timed) and did not meet [QR-2](LO1-requirements.md#qr-2) ([U4](#u4), [U5](#u5)); see [playtest-protocol.md](playtest-protocol.md).
  - I chose the planted bugs by hand. That was quick, but they only covered the faults I
    expected.
  - [D5](#d5)'s player-visible effect (jitter at high refresh rates) is inferred from the code
    path, not yet observed.
