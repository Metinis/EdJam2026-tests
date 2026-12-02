# LO2: Test Plan, Scaffolding and Instrumentation

> **IDs:** QA-1 frame time (p95 <= 16.7 ms), QA-2 download size, QA-3 portability, QA-4 fire rate, QR-1 easy to learn, QR-2 clear feedback. All IDs (FR, G, D, U, S, R, C): [README.md](README.md#id-key).

This plan covers the requirements from [LO1-requirements.md](LO1-requirements.md) (IDs
FR-*, QA-*, QR-*). It says how important each one is, when in development it gets tested,
which test helpers (scaffolding) and measuring tools (instrumentation) I built, and how good
the plan and the tools are.

## 1. Lifecycle

The game is built in small steps (game-jam style). Testing follows a **V-model** for each
step (Pezze & Young ch. 20): each development activity has a matching test activity.

| Development activity | Matching test activity | When it runs |
|---|---|---|
| Requirements (LO1 doc) | System tests, playtests, performance runs | Before each release build ([itch.io](https://metinis.itch.io/friday13th) upload) |
| Architecture: ECS systems + phases ([`core/ecs.c`](../src/game/core/ecs.c)) | Integration tests (flecs world, with or without Jolt) | When a system or its component interface changes |
| Module design: pure rule functions (`*_logic.c`, `*_stage.c`, [`outcome.c`](../src/game/core/outcome.c)) | Unit tests for each seam | Every build: `make test`, then CI on every push (LO5) |
| Code | Review / inspection checklist (LO5), sanitizers, coverage | Before merge |

The plan was to write the tests before new rule code (test-first). The seams (section 3) were
moved out of working code first and tested after. Their tests (e.g. the decision table in
[`tests/test_pistol.c`](../tests/test_pistol.c)) come from the LO1 requirements rather than the new code, so they also
check that the move didn't change behaviour. The bug fixes in LO4 were test-first: each
one already had a failing XFAIL test before the code changed.

How the test set grew with the plan:
- LO1: 2 suites, 19 tests.
- LO2: 6 suites, plus 4 seams.
- LO3: 9 suites, 87 tests. Integration tests and mutation testing added; one test added
  because a planted bug went unnoticed; 2 more seams.
- LO4: 91 unit + 16 integration tests, no XFAILs left. New tests came from the systematic
  mutants, physics coverage and the gap list (LO4 sec. 1).

## 2. Priorities and adequacy per requirement

Requirements are ranked by **risk** = how much a bug would hurt the player x how likely a
bug is (more likely where the code keeps state between frames or spans several systems). The Status
column shows the state at the end of LO4.

| Pri | Req | Why this priority | Level / phase | Adequate when... | Status |
|---|---|---|---|---|---|
| 1 | **[FR-5](LO1-requirements.md#fr-5)** safety (result can't change; timer frozen) | Wrong result = broken game; spans 3 systems | Unit (outcome rule) + system scenario | Every row of the outcome decision table and the "win then hit" scenario pass | **Done**: outcome table and latch tests pass. [S3](LO3-results.md#s3) confirmed [D3](LO3-results.md#d3) in play; the re-test passed after the LO4 fix |
| 1 | **[FR-6](LO1-requirements.md#fr-6)** liveness (restart) | Game stuck after a round = unplayable | System | Each transition Intro->Play->Win/Lose->Restart covered; 50 restarts with no resource growth | Partly: 300 physics create/destroy cycles (LO4); restarts checked by hand in [S1](LO3-results.md#s1)/S2 (LO3 section 4) |
| 2 | **[FR-2](LO1-requirements.md#fr-2)** pistol rules | Core loop; keeps state between frames | Unit | All 11 decision-table rules + ammo conservation pass; 100% branch coverage of [`pistol_logic.c`](../src/game/weapons/pistol_logic.c) | **Done**: 14 pass, 100% branch |
| 2 | **[FR-1](LO1-requirements.md#fr-1)** health | Core loop; used by 3 systems | Unit + flecs integration | Normal, edge and invalid values for damage and heal, hurt-timer decay through the scheduler | **Done**: 13 pass ([D2](LO3-results.md#d2) fixed in LO4) |
| 2 | **[FR-4](LO1-requirements.md#fr-4)** pickup | Win condition depends on it | Integration | Count, timer, HP and entity removal checked in a world with no window | **Done** (LO3): `collector_logic` seam + Jolt reach test |
| 3 | **[FR-9](LO1-requirements.md#fr-9)** allocator | Silent memory corruption | Unit | Boundary, chaining and randomised tests pass; no sanitizer reports | **Done**: 9 pass, plus 3 out-of-memory tests ([D1](LO3-results.md#d1) fixed in LO4) |
| 4 | **[FR-3](LO1-requirements.md#fr-3)** withdrawal stages | Visual only, but limits are a common place for bugs | Unit | Values just below, on and just above each threshold, plus a check that the stage never gets milder as the timer drops | **Done**: 7 pass, 100% branch |
| 4 | **[FR-7](LO1-requirements.md#fr-7)** enemy state machine | Complex, but faults are visible in play | Integration | Every state-machine transition exercised once | **Done** (LO3): `enemy_fsm` seam, 6/6 transitions |
| 4 | **[FR-8](LO1-requirements.md#fr-8)** level data | Cheap guard on map edits | Unit (static data) | Counts, finiteness, no overlapping pickups | **Done**: 5 pass |
| 5 | **[QA-1](LO1-requirements.md#qa-1)** performance | Matters, but depends on hardware | System | >= 10 runs of a fixed route; mean and p95 reported with spread | Done (LO4): 10 runs, **fails** when many enemies chase the player ([D6](LO3-results.md#d6)) |
| 5 | **[QA-4](LO1-requirements.md#qa-4)** fire rate | Fairness | Unit | At most one shot per 0.2 s at 30/60/144/240 FPS | **Done** |
| 5 | **[QA-3](LO1-requirements.md#qa-3)** portability | Would stop a release, but rare | CI | Native and web builds succeed | **Done** for Linux and web: LO5 CI builds the game for both on every push (its first run found [D8](LO3-results.md#d8)). Windows is built by hand |
| 6 | **[QR-1](LO1-requirements.md#qr-1)/2** usability | Subjective | Playtest | 3-5 players, think-aloud + questionnaire | Done with 2 players (LO4): [QR-1](LO1-requirements.md#qr-1) partly shown (T1 not timed), [QR-2](LO1-requirements.md#qr-2) not met |
| - | **[FR-10](LO1-requirements.md#fr-10)** physics spikes | Unlikely: the frame time is already capped | Integration | Injected dt spikes leave bodies above the floor | **Done** (LO3, integration): found defect [D5](LO3-results.md#d5) (a step counter was never reset, which can make movement jitter above 60 fps) |

## 3. Scaffolding built

The main problem (LO1 section 5) is that gameplay systems mix the rules with raylib input,
sound, animation, Jolt raycasts and the global `g_Ctx`. I added this scaffolding so
tests can call the rules directly:

| Scaffolding | What it is | Enables |
|---|---|---|
| **Test harness** [`tests/test.h`](../tests/test.h) | Header-only `TEST`/`CHECK`/`RUN`; `RUN_XFAIL` records a known bug without failing the suite, and an unexpected pass (XPASS) does fail it | All unit tests; known bugs stay visible |
| **Link-time stubs** [`tests/stubs_render.c`](../tests/stubs_render.c) | Fake `drawPush`, `DrawText`, `Fade`, ... that do nothing | Linking [`health.c`](../src/game/character/health.c) without raylib or a window |
| **flecs world with no window** | `ecs_init()` + the real component/system registration; `ecs_progress(world, dt)` with a set dt | [FR-1](LO1-requirements.md#fr-1) tested through the real flecs scheduler, with the same timing every run |
| **Seam: `pistolTick`** [`weapons/pistol_logic.c`](../src/game/weapons/pistol_logic.c) | Fire/reload decision moved out of `pistolSystem`; input arrives as a `PistolInput` struct and the result is a `PistolEvent` the system turns into sound, animation and raycast | [FR-2](LO1-requirements.md#fr-2) decision table, [QA-4](LO1-requirements.md#qa-4) timing |
| **Seam: `withdrawalStageFor`** [`player/withdrawal_stage.c`](../src/game/player/withdrawal_stage.c) | Threshold logic split out of the raylib-heavy [`withdrawal.c`](../src/game/player/withdrawal.c) | [FR-3](LO1-requirements.md#fr-3) boundary values |
| **Seam: `gameOutcome`** [`core/outcome.c`](../src/game/core/outcome.c) | End-of-round decision split out of `gameRun` | [FR-5](LO1-requirements.md#fr-5) decision table + defect scenario |
| **Seam: `mapSpawns`** [`core/map_spawns.c`](../src/game/core/map_spawns.c) | Spawn table moved into a data-only file with accessors | [FR-8](LO1-requirements.md#fr-8) static checks |
| **Fixed random seed** | `srand(13)` in the randomised arena test | Reproducible random tests |

LO3 added two more seams in the same way: `collectorTick` ([`player/collector_logic.c`](../src/game/player/collector_logic.c))
and `enemyNextState` ([`enemy/enemy_fsm.c`](../src/game/enemy/enemy_fsm.c)).

Added later: `malloc` fault injection with `-Wl,--wrap=malloc` (LO4 [G6](LO4-evaluation.md#g6)).

Tests use the named constants (e.g. `PISTOL_MAG`) instead of typing the numbers again,
so changing a value in the game doesn't break them. Values the tests need that used to be
private to a `.c` file (pickup reach, cigarette radius, physics step, region size) were
moved into their headers for this.

Each seam is a plain move: the system still calls the moved function. The only change is
that two animation checks (`pistolAnimCanFire`, `pistolAnimBusy`) now run every frame.
They only read values, so this changes nothing else.

## 4. Instrumentation built

| Instrument | Command | Output | Feeds |
|---|---|---|---|
| **Code coverage** (gcov, lines and branches) | `make coverage-unit` | `bin/coverage-unit.txt` (snapshot in [coverage-unit.txt](coverage-unit.txt)) | LO3 adequacy, LO4 targets |
| **Sanitizers** (ASan + UBSan) | `make test-san` (Linux/CI) | Test run aborts on memory errors or undefined behaviour | [FR-9](LO1-requirements.md#fr-9) robustness, LO5 CI |
| **Frame-time log** | `FRAME_LOG=run1.csv bin/game` | CSV, one row per frame: `frame,time_s,frame_ms,vsync,shadow_ms,...,present_ms` | [QA-1](LO1-requirements.md#qa-1) statistics (LO4) |
| **In-game profiler** (already in the game) | F2 | Rolling averages per pass and per ECS system in the log | Locating hot spots |
| **Debug toggles** (already in the game) | F1 panel: AI off, timer pause; G/H spawn | Repeatable manual scenarios | [FR-5](LO1-requirements.md#fr-5)/FR-7 exploratory checks |
| *Added later:* **llvm-cov** (clang's coverage tool) | `make coverage-integration` | Line/function/branch coverage of [`physics.c`](../src/game/core/physics.c) | LO4 [G5](LO4-evaluation.md#g5) |

At LO2 the four seams had 100% line and branch coverage, [`arena.c`](../src/memory/arena.c) 100% lines / 85.7%
branches and [`health.c`](../src/game/character/health.c) 45.7% lines. Numbers at the end of LO3 are in LO3
sec. 3.2; the current ones are in [coverage-unit.txt](coverage-unit.txt) and LO4 sec. 3.

## 5. Evaluation of the plan (2.2)

**Strengths.**
- The highest-risk *rules* are covered at unit level, each with a clear expected result.
- The 3 expected-fail (XFAIL) tests each found a real bug: memory that wasn't lined
  up correctly ([D1](LO3-results.md#d1)), negative damage healing the player
  ([D2](LO3-results.md#d2)), and a win turning into "YOU DIED" ([D3](LO3-results.md#d3)).
- The coverage numbers are reproducible with one command.

**Omissions and weaknesses:**

1. **There are few integration and system tests.** [FR-4](LO1-requirements.md#fr-4), [FR-6](LO1-requirements.md#fr-6) and [FR-7](LO1-requirements.md#fr-7) need a Jolt
   world (no window) plus fake `IsKeyPressed` input. [FR-5](LO1-requirements.md#fr-5) is only tested at unit level: the unit test
   shows the outcome rule can flip, but not that an enemy lands a hit after a win in real
   play. (See LO3 check [S3](LO3-results.md#s3) and LO4 gaps [G1](LO4-evaluation.md#g1), G2.)
2. **Unit tests only cover the seams.** They show `pistolTick` is right, but not that
   `pistolSystem` passes the right inputs into it (for example, that `mouseLocked` stops
   firing). Bugs in this wiring are left to review (LO5) and to playtesting.
3. **One person wrote the requirements, the code and the tests** (LO1 sec. 5). The XFAILs
   mark the places where a rule was unclear.
4. **Performance ([QA-1](LO1-requirements.md#qa-1)) relies on one machine and a manual route.** There is no scripted
   input, so run-to-run variation includes how the tester plays.
5. **Usability (QR-*) depends on a handful of playtesters**, so the results are
   only a rough guide.
6. **[FR-10](LO1-requirements.md#fr-10) is put off.** The frame-time cap makes a bug unlikely, and setting up Jolt for
   tests seemed to cost more than the risk justified. (LO3 built it anyway, and it found [D5](LO3-results.md#d5).)

The plan is good enough for the rules, and only partial for behaviour across systems and
for the measurable attributes. LO3 and LO4 work on that gap.

## 6. Evaluation of the instrumentation (2.4)

- **Coverage only shows which code ran.** 100% branch coverage of [`pistol_logic.c`](../src/game/weapons/pistol_logic.c) says
  every branch ran; the decision table, as the oracle, says whether each result was right.
  [`health.c`](../src/game/character/health.c) is low (46%) because its HUD/draw callbacks are only stubbed; that code
  needs a visual check, and the logic is better tested than the number suggests. In
  [`arena.c`](../src/memory/arena.c) both untaken branches are infeasible: the `assert` only fails if there is a bug,
  and `if (prev)` can't be false because `begin` is always set before the loop. Mutation
  testing, added in LO3, is a better measure of "enough".
- **Fake functions can hide bugs between systems.** A stubbed `drawPush` accepts anything,
  so a wrong payload size would not be noticed.
- **The frame log adds work per frame.** It costs one `fprintf` per frame and is flushed
  every 120 frames, which slightly changes what it measures. It records with vsync on, the
  way players play, while the F2 profiler turns vsync off to show the spare time per frame;
  the CSV's `vsync` column says which mode a row came from.
- **Testing the frame log found a bug.** A 25 s smoke run with `FRAME_LOG` (5,694 frames:
  mean 4.18 ms, p95 4.33 ms, vsync on, 240 Hz display) produced a CSV column named
  `(null)_ms`. `PASS_VIEWMODEL` had been added to `DrawPass` without updating the
  profiler's section tables, and the F2 report had been passing `NULL` to `%s` (undefined
  behaviour). I fixed it in `core/profile.{c,h}`. Unit tests can't reach a table that must
  list every value of an enum, so this became a review-checklist item in LO5.
- **One smoke run isn't a performance result.** The numbers above are from a single 25 s
  idle run on one 240 Hz machine. [QA-1](LO1-requirements.md#qa-1) needs repeated runs (done in LO3 and LO4).
- **Sanitizers don't run on the native Windows toolchain** (MinGW has no ASan runtime),
  so they only run on Linux CI.
- **Improvements:**
  - Fake raylib input (`IsKeyPressed`, `IsMouseButtonDown`) so whole systems can be
    run without a window.
  - Add a scripted-input "replay" mode so performance runs are repeatable.
  - Record peak memory alongside frame time for [QA-2](LO1-requirements.md#qa-2).
  - Add runtime `assert`s in debug builds for the value ranges that make 5 mutants
    equivalent (HP, ammo, magazines and cooldown >= 0; ammo <= `magCapacity`), so that
    claim is checked during play and not only in one review (LO5 C2).
