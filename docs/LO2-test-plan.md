# LO2: Test Plan, Scaffolding and Instrumentation

This plan covers the requirements from [LO1-requirements.md](LO1-requirements.md) (IDs
FR-*, QA-*, QR-*). It says how each is prioritised, where its testing sits in the
lifecycle, what scaffolding and instrumentation were built to make it testable, and how
good the plan and the instrumentation are.

## 1. Lifecycle

The game is developed incrementally (game-jam style, short feature increments). Testing
follows a **V-model applied per increment** (Y&P ch. 20):

| Development activity | Matching test activity | When it runs |
|---|---|---|
| Requirements (LO1 doc) | System tests, playtests, performance runs | Before each release build (itch.io upload) |
| Architecture: ECS systems + phases (`core/ecs.c`) | Integration tests (flecs world +/- Jolt) | When a system or its component interface changes |
| Module design: pure rule functions (`*_logic.c`, `*_stage.c`, `outcome.c`) | Unit tests for each seam | Every build: `make test`, then CI on every push (LO5) |
| Code | Review / inspection checklist (LO5), sanitizers, coverage | Before merge |

The plan was to write new rule logic test-first. In practice the seams were moved out of
working code first and then tested. Their tests (e.g. the decision table in
`tests/test_pistol.c`) come from the LO1 requirements, not from the new code, so they also
check that the move didn't change behaviour. The defect fixes in LO4 were test-first: each
one already had a failing XFAIL test before the code changed.

## 2. Priorities and adequacy per requirement

Requirements are ranked by **risk** = impact on the player x likelihood of a fault
(likelihood is higher where logic keeps state or spans several systems). The Status
column shows the state at the end of LO4.

| Pri | Req | Why this priority | Level / phase | Adequate when... | Status |
|---|---|---|---|---|---|
| 1 | **FR-5** safety (result can't change; timer frozen) | Wrong result = broken game; spans 3 systems | Unit (outcome rule) + system scenario | Every row of the outcome decision table and the "win then hit" scenario pass | Unit: 5 pass, **1 XFAIL (defect confirmed)**; system scenario planned. *Update: D3 fixed in LO4; latch tests and S3 re-test pass* |
| 1 | **FR-6** liveness (restart) | Soft-lock = unplayable | System | Each transition Intro->Play->Win/Lose->Restart covered; 50 restarts with no resource growth | Partly: 300 physics create/destroy cycles (LO4); restarts checked by hand in S1/S2 (LO3 section 4) |
| 2 | **FR-2** pistol rules | Core loop; stateful | Unit | All 11 decision-table rules + ammo conservation pass; 100% branch coverage of `pistol_logic.c` | **Done**: 14 pass, 100% branch |
| 2 | **FR-1** health | Core loop; used by 3 systems | Unit + flecs integration | EP/BVA on damage and heal, hurt-timer decay through the scheduler | **Done**: 12 pass (D2 fixed in LO4) |
| 2 | **FR-4** pickup | Win condition depends on it | Integration | Count, timer, HP and entity removal checked in a headless world | **Done** (LO3): `collector_logic` seam + Jolt reach test |
| 3 | **FR-9** allocator | Silent memory corruption | Unit | Boundary, chaining and randomised tests pass; no sanitizer reports | **Done**: 9 pass, plus 3 out-of-memory tests (D1 fixed in LO4) |
| 4 | **FR-3** withdrawal stages | Visual only, but threshold bugs are classic | Unit | Each boundary at value +/- eps, plus monotonicity | **Done**: 7 pass, 100% branch |
| 4 | **FR-7** enemy FSM | Complex, but faults are visible in play | Integration | Every FSM transition exercised once | **Done** (LO3): `enemy_fsm` seam, 6/6 transitions |
| 4 | **FR-8** level data | Cheap guard on map edits | Unit (static data) | Counts, finiteness, no overlapping pickups | **Done**: 5 pass |
| 5 | **QA-1** performance | Matters, but depends on hardware | System | >= 10 runs of a fixed route; mean and p95 reported with spread | Done (LO4): 10 runs, **fails** under enemy load (D6) |
| 5 | **QA-4** fire rate | Fairness | Unit | <= 5 shots/s at 30/60/144/240 FPS | **Done** |
| 5 | **QA-3** portability | Release blocker but rare | CI | Native and web builds succeed | Partly: built manually (native and web, 23.0 MB). LO5 CI builds and runs the tests on Linux but not the game (needs GPU libraries) |
| 6 | **QR-1/2** usability | Subjective | Playtest | 3-5 players, think-aloud + questionnaire | Done with 2 players (LO4): QR-1 met, QR-2 not met |
| - | **FR-10** physics spikes | Low likelihood: dt is already clamped | Integration | Injected dt spikes leave bodies above the floor | **Done** (LO3, integration): found defect D5 |

## 3. Scaffolding built

The main obstacle (LO1 section 5) is that gameplay systems mix rules with raylib input, sound,
animation, Jolt raycasts and the global `g_Ctx`. Scaffolding was added so the rules can be
driven directly:

| Scaffolding | What it is | Enables |
|---|---|---|
| **Test harness** `tests/test.h` | Header-only `TEST`/`CHECK`/`RUN`; `RUN_XFAIL` records known defects without failing the suite, and an unexpected pass (XPASS) *does* fail it | All unit tests; defects stay visible |
| **Link-time stubs** `tests/stubs_render.c` | No-op `drawPush`, `DrawText`, `Fade`, ... | Linking `health.c` without raylib or a window |
| **Headless flecs world** | `ecs_init()` + the real component/system registration; `ecs_progress(world, dt)` with a scripted dt | FR-1 integration through the real scheduler, deterministic time |
| **Seam: `pistolTick`** `weapons/pistol_logic.c` | Fire/reload decision moved out of `pistolSystem`; input arrives as a `PistolInput` struct and the result is a `PistolEvent` the system turns into sound, animation and raycast | FR-2 decision table, QA-4 timing |
| **Seam: `withdrawalStageFor`** `player/withdrawal_stage.c` | Threshold logic split out of the raylib-heavy `withdrawal.c` | FR-3 BVA |
| **Seam: `gameOutcome`** `core/outcome.c` | End-of-round decision split out of `gameRun` | FR-5 decision table + defect scenario |
| **Seam: `mapSpawns`** `core/map_spawns.c` | Spawn table moved into a data-only file with accessors | FR-8 static checks |
| **Fixed RNG seed** | `srand(13)` in the randomised arena test | Reproducible random tests |

LO3 added two more seams in the same way: `collectorTick` (`player/collector_logic.c`)
and `enemyNextState` (`enemy/enemy_fsm.c`).

Each seam is a plain move: the system still calls the extracted function, and the only
behavioural difference is that the two animation queries (`pistolAnimCanFire`,
`pistolAnimBusy`) are now evaluated every frame. Both are side-effect-free `const` reads.

## 4. Instrumentation built

| Instrument | Command | Output | Feeds |
|---|---|---|---|
| **Structural coverage** (gcov, line + branch) | `make coverage` | `bin/coverage.txt` (snapshot in [coverage.txt](coverage.txt)) | LO3 adequacy, LO4 targets |
| **Sanitizers** (ASan + UBSan) | `make test-san` (Linux/CI) | Test run aborts on memory or UB errors | FR-9 robustness, LO5 CI |
| **Frame-time log** | `FRAME_LOG=run1.csv bin/game` | CSV, one row per frame: `frame,time_s,frame_ms,vsync,shadow_ms,...,present_ms` | QA-1 statistics (LO4) |
| **In-game profiler** (already in the game) | F2 | Rolling averages per pass and per ECS system in the log | Locating hot spots |
| **Debug toggles** (already in the game) | F1 panel: AI off, timer pause; G/H spawn | Repeatable manual scenarios | FR-5/FR-7 exploratory checks |

Coverage snapshot at LO2 (`make coverage`):

| File | Lines | Branches taken |
|---|---|---|
| `weapons/pistol_logic.c` | 100% of 14 | 100% of 20 |
| `player/withdrawal_stage.c` | 100% of 5 | 100% of 6 |
| `core/outcome.c` | 100% of 6 | 100% of 8 |
| `core/map_spawns.c` | 100% of 9 | 100% of 2 |
| `memory/arena.c` | 100% of 35 | 85.7% of 14 |
| `character/health.c` | 45.7% of 35 | 58.3% of 12 |

## 5. Evaluation of the plan (2.2)

**Strengths.**
- The highest-risk *rules* are covered at unit level with explicit oracles.
- The 3 XFAILs exposed real problems in the code.
- The coverage numbers are reproducible with one command.

**Omissions and weaknesses:**

1. **Integration and system levels are thin.** FR-4, FR-6 and FR-7 need a headless Jolt
   world plus stubs for `IsKeyPressed`. FR-5 is only proven at unit level: the unit test
   shows the outcome rule can flip, but not that an enemy lands a hit after a win in real
   play. (LO3 added a Jolt test fixture, two more seams and the S3 play test, which
   confirmed the bug. Input stubs were never built; see LO4 G1/G2.)
2. **Unit tests cover the extracted seams, not the code around them.** The tests show
   `pistolTick` is right. They don't show `pistolSystem` wires the right inputs into it
   (for example, that `mouseLocked` gates firing). Wiring faults are left to review (LO5)
   and to playtesting.
3. **The same person wrote the requirements, the code and the tests.** A misunderstood
   rule would end up in both the code and the tests. The XFAILs mark the places where a
   rule was unclear.
4. **Performance (QA-1) relies on one machine and a manual route.** There is no scripted
   input, so run-to-run variation includes how the tester plays.
5. **Usability (QR-*) depends on a handful of playtesters**, so the results are
   only a rough guide.
6. **FR-10 is deferred.** The dt clamp makes a fault unlikely, and building a Jolt test
   fixture costs more than the risk seemed to justify. (LO3 built the fixture anyway for
   FR-4, and the FR-10 tests then found defect D5.)

The plan is adequate for the rule logic and partial for cross-system behaviour and the
measurable attributes. LO3 and LO4 work on that gap.

## 6. Evaluation of the instrumentation (2.4)

- **Coverage only measures execution.** 100% branch coverage of `pistol_logic.c` says
  every branch ran; the decision table, as the oracle, says whether each result was right.
  - `health.c` is low (46%) because its HUD/draw callbacks are only stubbed. That code
    needs a visual check, not unit tests, so the number understates how well the
    *logic* is tested.
  - In `arena.c`, the two untaken branches are the `assert` failure path and `if (prev)`
    being false. The second is **infeasible**: `begin` is always set before the loop,
    so 100% of feasible branches are covered.
  - Mutation testing is a better adequacy measure; it was added in LO3.
- **Link-time stubs can hide integration faults.** A stubbed `drawPush` accepts anything,
  so a wrong payload size would not be noticed.
- **The frame log adds work per frame.** It costs one `fprintf` per frame and is flushed
  every 120 frames, which slightly changes what it measures.
  - It records with vsync **on**, which matches what players experience. The F2 profiler
    turns vsync off, which shows headroom but changes the system under test.
  - Both are needed, and the CSV's `vsync` column says which mode a row came from.
- **The instrumentation was itself tested, and that found a defect.** A 25 s smoke run with
  `FRAME_LOG` (5,694 frames: mean 4.18 ms, p95 4.33 ms, vsync on, 240 Hz display)
  produced a CSV column named `(null)_ms`.
  - Cause: `PASS_VIEWMODEL` had been added to `DrawPass` without updating the profiler's
    section tables. The existing F2 report had been passing `NULL` to `%s`, which is
    undefined behaviour.
  - Fixed in `core/profile.{c,h}`.
  - This is a "table must mirror an enum" fault that unit tests don't reach. It is a
    review-checklist item for LO5.
- **One smoke run isn't a performance result.** The numbers above are from a single 25 s
  idle run on one 240 Hz machine. QA-1 needs repeated runs (done in LO3 and LO4).
- **Sanitizers don't run on the native Windows toolchain** (MinGW has no ASan runtime),
  so they only run on Linux CI.
- **Improvements:**
  - Stub raylib input (`IsKeyPressed`, `IsMouseButtonDown`) so whole systems can be
    driven headless.
  - Add a scripted-input "replay" mode so performance runs are repeatable.
  - Record peak memory alongside frame time for QA-2.

## 7. Portfolio draft: LO2 section

> **2.1 Construction of the test plan.** `docs/LO2-test-plan.md` ranks the LO1
> requirements by risk (impact x likelihood) and places each in a per-increment V-model:
> unit tests for pure rule functions, integration tests on a headless
> flecs world, and system, performance and playtests before release. Each requirement has
> an adequacy condition and a status.
>
> **2.2 Evaluation of the plan.** The plan is adequate for rule logic (FR-1/2/3/5/8/9 have
> explicit oracles, and three expected-fail tests document confirmed defects) but thin at
> integration and system level. The document lists six omissions: wiring between seams
> and systems is untested, the same person wrote the requirements and the tests, performance depends on one machine
> and a manual route, the playtest sample is small, and FR-10 is deferred. It explains
> how each affects confidence.
>
> **2.3 Instrumentation.** I added scaffolding to make the game testable:
> - four pure seams (`pistolTick`, `withdrawalStageFor`, `gameOutcome`, `mapSpawns`)
>   extracted from raylib-coupled systems;
> - link-time render stubs;
> - a headless flecs world with scripted dt;
> - a header-only harness with XFAIL support.
>
> For instrumentation, I added gcov line and branch coverage (`make coverage`),
> ASan/UBSan (`make test-san`) and a per-frame CSV timing log (`FRAME_LOG`) for the
> performance requirement. At LO2, `make test` ran 51 tests in 6 suites (48 pass, 3
> documented expected failures).
>
> **2.4 Evaluation of the instrumentation.** The seams reach 100% line and branch
> coverage, though coverage only shows which code ran. The arena's
> uncovered branches are shown to be infeasible, and `health.c`'s 46% is draw code that is
> intentionally stubbed. Stubs can mask integration faults. The frame log slightly changes timing
> slightly, and the profiler changes vsync, so the CSV records the mode. Proposed
> improvements are input stubs, a replay mode for repeatable performance runs, and
> memory tracking.
