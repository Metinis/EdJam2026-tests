# LO2 — Test Plan, Scaffolding and Instrumentation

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
| Architecture: ECS systems + phases (`core/ecs.c`) | Integration tests (flecs world ± Jolt) | When a system or its component interface changes |
| Module design: pure rule functions (`*_logic.c`, `*_stage.c`, `outcome.c`) | Unit tests, written **test-first** for each new seam | Every build: `make test`, then CI on every push (LO5) |
| Code | Review / inspection checklist (LO5), sanitizers, coverage | Before merge |

From now on, new rule logic is written TDD-style: test first, then the seam function.
The existing seams were extracted from working code first. Their tests (e.g. the decision
table in `tests/test_pistol.c`) were derived from the LO1 requirement statements rather
than from the new code, and they now act as the regression check for that extraction.

## 2. Priorities and adequacy per requirement

Requirements are ranked by **risk** = impact on the player × likelihood of a fault
(likelihood is higher where logic is stateful or spans systems).

| Pri | Req | Why this priority | Level / phase | Adequate when… | Status |
|---|---|---|---|---|---|
| 1 | **FR-5** safety (result can't change; timer frozen) | Wrong result = broken game; spans 3 systems | Unit (outcome rule) + system scenario | Every row of the outcome decision table and the "win then hit" scenario pass | Unit: 5 pass, **1 XFAIL (defect confirmed)**; system scenario planned |
| 1 | **FR-6** liveness (restart) | Soft-lock = unplayable | System | Each transition Intro→Play→Win/Lose→Restart covered; 50 restarts with no resource growth | Partly (LO3): 25 physics create/destroy cycles; system checklist in LO3 §4 |
| 2 | **FR-2** pistol rules | Core loop; stateful | Unit | All 11 decision-table rules + ammo conservation pass; 100% branch coverage of `pistol_logic.c` | **Done**: 14 pass, 100% branch |
| 2 | **FR-1** health | Core loop; used by 3 systems | Unit + flecs integration | EP/BVA on damage and heal, hurt-timer decay through the scheduler | **Done**: 10 pass, 1 XFAIL (spec question) |
| 2 | **FR-4** pickup | Win condition depends on it | Integration | Count, timer, HP and entity removal checked in a headless world | **Done** (LO3): `collector_logic` seam + Jolt reach test |
| 3 | **FR-9** allocator | Silent memory corruption | Unit | Boundary, chaining and randomised tests pass; no sanitizer reports | **Done**: 7 pass, 1 XFAIL (alignment) |
| 4 | **FR-3** withdrawal stages | Visual only, but threshold bugs are classic | Unit | Each boundary at value ± ε, plus monotonicity | **Done**: 7 pass, 100% branch |
| 4 | **FR-7** enemy FSM | Complex, but faults are visible in play | Integration | Every FSM transition exercised once | **Done** (LO3): `enemy_fsm` seam, 6/6 transitions |
| 4 | **FR-8** level data | Cheap guard on map edits | Unit (static data) | Counts, finiteness, no overlapping pickups | **Done**: 5 pass |
| 5 | **QA-1** performance | Matters, but depends on hardware | System | ≥ 10 runs of a fixed route; mean and p95 reported with spread | Instrumented (`FRAME_LOG`) |
| 5 | **QA-4** fire rate | Fairness | Unit | ≤ 5 shots/s at 30/60/144/240 FPS | **Done** |
| 5 | **QA-3** portability | Release blocker but rare | CI | Native and web builds succeed | Planned (LO5 CI) |
| 6 | **QR-1/2** usability | Subjective | Playtest | 3–5 players, think-aloud + questionnaire | Planned |
| — | **FR-10** physics spikes | Low likelihood: dt is already clamped | Integration | Injected dt spikes leave bodies above the floor | **Done** (LO3, integration): found defect D5 |

## 3. Scaffolding built

The main obstacle (LO1 §5) is that gameplay systems mix rules with raylib input, sound,
animation, Jolt raycasts and the global `g_Ctx`. Scaffolding was added so the rules can be
driven directly:

| Scaffolding | What it is | Enables |
|---|---|---|
| **Test harness** `tests/test.h` | Header-only `TEST`/`CHECK`/`RUN`; `RUN_XFAIL` records known defects without failing the suite, and an unexpected pass (XPASS) *does* fail it | All unit tests; defects stay visible |
| **Link-time stubs** `tests/stubs_render.c` | No-op `drawPush`, `DrawText`, `Fade`, … | Linking `health.c` without raylib or a window |
| **Headless flecs world** | `ecs_init()` + the real component/system registration; `ecs_progress(world, dt)` with a scripted dt | FR-1 integration through the real scheduler, deterministic time |
| **Seam: `pistolTick`** `weapons/pistol_logic.c` | Fire/reload decision moved out of `pistolSystem`; input arrives as a `PistolInput` struct and the result is a `PistolEvent` the system turns into sound, animation and raycast | FR-2 decision table, QA-4 timing |
| **Seam: `withdrawalStageFor`** `player/withdrawal_stage.c` | Threshold logic split out of the raylib-heavy `withdrawal.c` | FR-3 BVA |
| **Seam: `gameOutcome`** `core/outcome.c` | End-of-round decision split out of `gameRun` | FR-5 decision table + defect scenario |
| **Seam: `mapSpawns`** `core/map_spawns.c` | Spawn table moved into a data-only file with accessors | FR-8 static checks |
| **Fixed RNG seed** | `srand(13)` in the randomised arena test | Reproducible random tests |

Each seam is a pure move: the system still calls the extracted function, and the only
behavioural difference is that the two animation queries (`pistolAnimCanFire`,
`pistolAnimBusy`) are now evaluated every frame. Both are side-effect-free `const` reads.

## 4. Instrumentation built

| Instrument | Command | Output | Feeds |
|---|---|---|---|
| **Structural coverage** (gcov, line + branch) | `make coverage` | `bin/coverage.txt` (snapshot in [coverage.txt](coverage.txt)) | LO3 adequacy, LO4 targets |
| **Sanitizers** (ASan + UBSan) | `make test-san` (Linux/CI) | Test run aborts on memory or UB errors | FR-9 robustness, LO5 CI |
| **Frame-time log** | `FRAME_LOG=run1.csv bin/game` | CSV, one row per frame: `frame,time_s,frame_ms,vsync,shadow_ms,…,present_ms` | QA-1 statistics (LO4) |
| **In-game profiler** (existing) | F2 | Rolling averages per pass and per ECS system in the log | Locating hot spots |
| **Debug toggles** (existing) | F1 panel: AI off, timer pause; G/H spawn | Repeatable manual scenarios | FR-5/FR-7 exploratory checks |

Coverage snapshot (`make coverage`, current suite):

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
- The 3 XFAILs show the plan finds real problems, rather than just confirming the code.
- The coverage numbers are reproducible with one command.

**Omissions and weaknesses:**

1. **Integration and system levels are thin.** FR-4, FR-6 and FR-7 need a headless Jolt
   world plus stubs for `IsKeyPressed`. FR-5 is only proven at unit level: the unit test
   shows the outcome rule can flip, but not that an enemy *actually* lands a hit after a
   win in real play.
2. **Unit tests cover the extracted seams, not the code around them.** The tests show
   `pistolTick` is right. They don't show `pistolSystem` wires the right inputs into it
   (for example, that `mouseLocked` gates firing). Wiring faults are left to review (LO5)
   and to playtesting.
3. **No written specification.** The oracles were taken from the code and the jam brief,
   so a misunderstood rule would be encoded in both the code and the tests. The XFAILs are
   the places where the reading was ambiguous.
4. **Performance (QA-1) relies on one machine and a manual route.** There is no scripted
   input, so run-to-run variation includes how the tester plays.
5. **Usability (QR-*) depends on a handful of playtesters**, so the results are
   indicative only.
6. **FR-10 is deferred.** The dt clamp makes a fault unlikely, and building a Jolt test
   fixture costs more than the risk justifies right now.

**Overall:** the plan is adequate for the rule logic, and partial for cross-system
behaviour and the measurable attributes. Closing that gap is the main item for LO3/LO4.

## 6. Evaluation of the instrumentation (2.4)

- **Coverage measures execution, not correctness.** 100% branch coverage of
  `pistol_logic.c` says every branch ran. The *oracle* (the decision table) is what makes
  that meaningful.
  - `health.c` is low (46%) because its HUD/draw callbacks are only stubbed. That code
    needs a visual check, not unit tests, so the number understates how well the
    *logic* is tested.
  - In `arena.c`, the two untaken branches are the `assert` failure path and `if (prev)`
    being false. The second is **infeasible**: `begin` is always set before the loop,
    so effectively 100% of feasible branches are covered.
  - A better adequacy measure would be mutation testing (LO4).
- **Link-time stubs can hide integration faults.** A stubbed `drawPush` accepts anything,
  so a wrong payload size would not be noticed.
- **The frame log adds work per frame.** It costs one `fprintf` per frame and is flushed
  every 120 frames, which slightly perturbs what it measures.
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
  idle run on one 240 Hz machine. QA-1 still needs repeated scripted runs.
- **Sanitizers don't run on the native Windows toolchain** (MinGW has no ASan runtime),
  so they only run on Linux CI.
- **Improvements:**
  - Stub raylib input (`IsKeyPressed`, `IsMouseButtonDown`) so whole systems can be
    driven headless.
  - Add a scripted-input "replay" mode so performance runs are repeatable.
  - Record peak memory alongside frame time for QA-2.

## 7. Portfolio draft — LO2 section

> **2.1 Construction of the test plan.** `docs/LO2-test-plan.md` ranks the LO1
> requirements by risk (impact × likelihood) and places each in a per-increment V-model:
> unit tests written test-first for pure rule functions, integration tests on a headless
> flecs world, and system, performance and playtests before release. Each requirement has
> an adequacy condition and a status.
>
> **2.2 Evaluation of the plan.** The plan is adequate for rule logic (FR-1/2/3/5/8/9 have
> explicit oracles, and three expected-fail tests document confirmed defects) but thin at
> integration and system level. The document lists six omissions: wiring between seams
> and systems is untested, there is no written spec, performance depends on one machine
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
> performance requirement. `make test` now runs 51 tests in 6 suites (48 pass, 3 documented expected failures).
>
> **2.4 Evaluation of the instrumentation.** The seams reach 100% line and branch
> coverage, but I note coverage measures execution, not correctness. The arena's
> uncovered branches are shown to be infeasible, and `health.c`'s 46% is draw code that is
> intentionally stubbed. Stubs can mask integration faults. The frame log perturbs timing
> slightly, and the profiler changes vsync, so the CSV records the mode. Proposed
> improvements are input stubs, a replay mode for repeatable performance runs, and
> memory tracking.
