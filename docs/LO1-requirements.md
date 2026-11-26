# LO1: Requirements Analysis and Test Strategy

**System under test:** *Friday the 13th*, a first-person survival game written in C23 on
raylib (rendering, input, audio), flecs (ECS scheduling) and JoltC (physics). It ships
natively (Windows/Linux/macOS) and as a WebAssembly build for itch.io.

**Rules of play.** After a 4.5 s intro the player has a pistol (13 rounds x 13 magazines)
and 100 HP in a courtyard with 26 enemies and 16 cigarettes. Picking up a cigarette (E)
heals 20 HP and resets a 30 s withdrawal timer; if the timer runs out the player dies.
Enemies chase and hit for 25 HP. Collect **13** cigarettes to win; at 0 HP you lose. After
either outcome the game restarts automatically.

Requirements were derived from the code (the game has no written spec), the jam brief, and
the stakeholders below. Where the code implies a rule, its source location is given so the requirement can be
traced back to the code. Paths are relative to `src/game/` unless noted, and line numbers
are for the final (LO5) version of the code.

---

## 1. Stakeholders

| Stakeholder | Cares about |
|---|---|
| **Player** (desktop) | Fair rules, responsive controls, smooth frame rate, a clear goal |
| **Web player** (itch.io) | Game loads quickly in a browser and runs on modest hardware |
| **Developers** (jam team) | Changing systems without regressions; fast build/iterate loop |
| **Jam judges / course auditor** | Game is completable, rules behave as described, builds reproducibly |

## 2. Requirements by type

Types follow the categories from the LO1 tutorial: functional (correctness, safety, liveness,
robustness), measurable quality attributes, and qualitative requirements.

### 2.1 Functional: correctness

| ID | Level | Requirement | Source |
|---|---|---|---|
| **FR-1** | Unit | Damage reduces HP and clamps at 0; healing adds HP, caps at `maxHealth`, and does nothing to a dead actor (HP <= 0). Damage <= 0 is invalid input and is ignored (decision made in LO4 after test FR-1/D2). Damage restarts the hurt-flash timer, which decays to 0. | `character/health.c:9-47` |
| **FR-2** | Unit | Pistol starts with 13 rounds and 13 spare magazines. A shot needs ammo > 0 and cooldown <= 0 and costs one round; shots are >= 0.2 s apart. Reload is allowed only if `magCount > 0 && ammo < capacity`, and triggers automatically at 0 ammo. | `weapons/pistol_logic.h:9-11`, `weapons/pistol_logic.c:13-28` |
| **FR-3** | Unit | Withdrawal stage is chosen by the fraction of the 30 s timer left: > 0.6 Calm, > 0.35 Craving, > 0.15 Tweaking, otherwise Hallucinating. | `player/withdrawal_stage.h:16-18`, `player/withdrawal_stage.c` |
| **FR-4** | Integration | Picking up a cigarette adds 1 to the count, removes the pickup, resets the timer to 30 s, starts the smoking animation and heals 20 HP. | `player/collector.c:17, 74-79` |
| **FR-7** | Integration | Enemy behaviour follows the FSM IDLE ->(sees player within 35 m)-> HURT/scream -> CHASE ->(<= 2.2 m)-> ATTACK -> CHASE; it returns to IDLE after 6 s without line of sight. Being shot while IDLE -> CHASE; HP <= 0 -> the enemy is destroyed. | `enemy/enemy.c:31, 104-130, 191-246`, `enemy/enemy_fsm.h:17-20` |

### 2.2 Functional: safety ("bad things never happen")

| ID | Level | Requirement | Source |
|---|---|---|---|
| **FR-5** | System | The withdrawal timer never runs during the intro, while smoking, or after the game has ended. Once a result (win/lose) is reached it cannot change, and the player cannot be damaged before play starts. | `player/collector.c:66`, `core/game.c:301-303, 378`, `core/outcome.c` |
| **FR-8** | Unit (data) | The level is winnable: the map holds >= 13 cigarettes (it has 16) and exactly one player spawn. | `core/map_spawns.c`, `player/collector.h:12` |

> *Analysis note (FR-5):* in the LO1 code, `enemySystem` did not check
> `gameIsPlaying()`, and the end-of-round check in `gameRun` tested death before victory.
> So a player who had just collected the 13th cigarette could still be hit during the
> end fade and shown "YOU DIED". This was a *suspected* defect found by reading the code.
> LO3 confirmed it (defect D3) and LO4 fixed it.

### 2.3 Functional: liveness ("something good eventually happens")

| ID | Level | Requirement | Source |
|---|---|---|---|
| **FR-6** | System | From every end state (win or death) the game returns to a fresh, playable state within END_FADE + END_HOLD (~ 3 s), with the same entity counts and the player at full HP. Repeated restarts must not leak resources (e.g. light slots, see the comment at `core/game.c:409`). | `core/game.c:332-341, 378-392, 409` |

### 2.4 Functional: robustness

| ID | Level | Requirement | Source |
|---|---|---|---|
| **FR-9** | Unit | The arena allocator returns writable, non-overlapping memory for any size (including 0 and > 4 KB region size), keeps earlier blocks intact when it chains new regions, and returns memory aligned for any type. | `src/memory/arena.c` |
| **FR-10** | Integration | Physics stays stable under frame-time spikes: frame dt is clamped (0.1 s gameplay, 0.25 s physics) and integrated in fixed 1/60 s steps, so a stall never lets bodies tunnel through the map. | `core/game.c:353`, `core/physics.c:318-332` |

### 2.5 Measurable quality attributes

| ID | Level | Attribute | Requirement (measurable form) | Measurement |
|---|---|---|---|---|
| **QA-1** | System | Performance | Native build averages >= 60 FPS, with 95th-percentile frame time <= 16.7 ms, on the reference machine during a scripted 60 s run. | Built-in profiler (F2, `core/profile.c`) logs avg ms/FPS and per-pass/per-system timings every 2 s |
| **QA-2** | System | Resource use | Web download (`index.wasm` + `index.data`) <= 40 MB; runs inside the 128 MB initial wasm heap without growing during a full play-through. | File sizes after `make web`; browser memory profiler |
| **QA-3** | System | Portability | `make` succeeds without warnings-as-errors failures on Windows (MSYS2 UCRT64) and Linux, and `make web` succeeds with emscripten. | CI build matrix (LO5) |
| **QA-4** | Integration | Timing | Player shots are rate-limited to one every 0.2 s +/- one frame, whatever the frame rate. | Unit test on the fire-cooldown logic with variable dt |

### 2.6 Qualitative requirements

| ID | Level | Requirement | How it can be assessed |
|---|---|---|---|
| **QR-1** | System | Learnability: a new player understands the goal (find cigarettes, collect 13) within the first minute without external instructions. | Think-aloud playtests with 3-5 people plus a short questionnaire |
| **QR-2** | System | Feedback: damage, low timer and withdrawal stages are clearly perceivable (red flash, vignette, messages). | Heuristic evaluation checklist; playtest observations |

## 3. Requirement levels and system decomposition

The game is an ECS: systems run in phases registered in `core/ecs.c:38-63`, which gives a
natural three-level split.

| Level | What lives there | Requirements |
|---|---|---|
| **Unit** | Pure or nearly pure functions and data: allocator, HP arithmetic, stage thresholds, pistol state, spawn table | FR-1, FR-2, FR-3, FR-8, FR-9, QA-4 |
| **Integration** | ECS systems working together with flecs scheduling and Jolt physics: collector <-> health <-> smoking <-> withdrawal; enemy AI <-> physics raycasts <-> health; physics stepping | FR-4, FR-7, FR-10 |
| **System** | The whole game loop as the player experiences it, on each platform | FR-5, FR-6, QA-1, QA-2, QA-3, QR-1, QR-2 |

Key integration seams to test:

- **collector -> health:** pickup heals (`healthHeal`), and timer expiry kills (sets HP to 0).
- **enemy -> health:** an attack hit calls `healthDamage` at 55 % of the attack animation.
- **health / collector -> game:** `gameRun` reads HP and the cigarette count to decide the
  outcome and restart.
- **all -> physics:** pickups and line of sight use `physicsRaycast`; movement uses the
  fixed-step accumulator.

## 4. Test approach per requirement

| ID | Approach | Why it fits | Oracle |
|---|---|---|---|
| FR-1 | Equivalence partitioning + boundary values (HP = 0, = max, damage = remaining HP, overkill, negative input) on a headless flecs world | Simple arithmetic with clear partitions; boundaries are where clamping bugs hide | Expected values from the rule |
| FR-2 | Decision table over (fire, reload, ammo, magCount, cooldown, animBusy) plus state-transition tests | Behaviour depends on combinations of conditions | Decision table |
| FR-3 | Boundary-value analysis at 0.6 / 0.35 / 0.15 (just above, at, below) | Threshold logic is a classic off-by-one site (`>` vs `>=`) | Threshold spec |
| FR-4 | Integration test: flecs + Jolt world, cigarette placed in front of the player, input stubbed | Behaviour only exists when systems interact | Count, timer, HP, entity removed |
| FR-5 | Scenario tests with a scripted clock: damage during the intro; enemy hit after the 13th pickup; smoking pauses the timer | Safety properties are about forbidden sequences, so they need negative scenarios | "Must never" assertions |
| FR-6 | Model-based testing on the game-state machine (Intro -> Play -> Win/Lose -> Restart), covering every transition; soak test of N restarts | Liveness is a property of the state machine; leaks show up only over many cycles | State reached in time; counts and resources stable |
| FR-7 | State-transition coverage (every edge of the enemy FSM) in a headless physics world with a scripted player position | The FSM is explicit, so transition coverage is a meaningful adequacy measure | FSM diagram |
| FR-8 | Static data assertions on `SPAWNS[]` | Cheap and deterministic; guards level edits | Counts |
| FR-9 | Example-based + randomised (property-style, fixed seed) unit tests; run under sanitizers | The allocator has a large input space and failures are silent memory corruption | Pattern written = pattern read; alignment check |
| FR-10 | Inject large dt values; assert step counts and that a falling body stays above the floor | Spikes are hard to reproduce by playing, easy to inject | Position invariants |
| QA-1 | Repeated timed runs on a fixed route, collecting profiler logs; report mean and p95 with spread | Performance is noisy, so it needs statistics over runs (links to LO4) | Thresholds above |
| QA-2 | Measure build file sizes and peak heap after a scripted play-through | Directly measurable | Thresholds above |
| QA-3 | CI build matrix | Only automation can check every platform on every change | Build exit status |
| QA-4 | Unit test with variable dt sequences | Timing logic is deterministic given dt | 0.2 s +/- dt |
| QR-1/2 | Exploratory playtesting, think-aloud sessions, questionnaire | These cannot be automated; human judgement *is* the oracle | Questionnaire results |

**Approaches judged *not* appropriate:**

- Exhaustive or random input testing of the full real-time game: the input space (mouse,
  keys, timing) is effectively infinite, and there is no automatic oracle for most frames.
- Pixel/screenshot comparison for rendering: GPU and driver differences make it brittle,
  and the visual effects are intentionally random (withdrawal lines, smoke).
- Automated checks for "fun" or "atmosphere" (QR-*): human evaluation only.

## 5. Appropriateness and limitations of the chosen approaches

- **Testability is limited by coupling.** Most gameplay systems read the global `g_Ctx`,
  call raylib input directly (`IsKeyPressed`, `IsMouseButtonDown`) and cast rays through Jolt.
  Unit testing them needs seams: link-time stubs (already used for rendering in
  `tests/stubs_render.c`), or small refactors such as moving the pistol rules into a pure
  `pistolTick(...)` function. Without seams, FR-2/FR-3/FR-7 could only be tested at
  integration level, where a failure is harder to pin down. (LO2 and LO3 added these seams.)
- **Non-determinism.** Withdrawal lines, enemy timing and smoke use raylib's
  `GetRandomValue`, and frame dt varies. Tests must fix the seed and feed a scripted dt, or
  results will not be reproducible.
- **Missing oracles.** Rendering, audio and animation blending have no practical automated
  oracle, so tests can only check the *state* that drives them (e.g. `hurtTimer`), not what
  the player sees or hears.
- **Performance depends on the environment.** QA-1 results only hold for the reference
  machine and a scripted route. Real players' hardware and browsers vary, and a vsync-locked
  build hides headroom (the profiler turns vsync off, which changes the very thing measured).
- **No written specification.** Requirements were reverse-engineered from the code, so there
  is a risk of "testing that the code does what the code does". Open questions found by
  the analysis (negative damage; win vs. death priority in FR-5) are recorded as expected
  failures instead of being quietly treated as correct behaviour.
- **Qualitative requirements** depend on a small playtest sample, so the evidence is
  only a rough guide, not statistically strong.

## 6. Traceability (initial; extended in LO2/LO3)

Run all tests with `make test` and coverage with `make coverage` from the repo root (MSYS2 UCRT64 or Linux; no `make libs`
needed).

| Requirement | Test | Status |
|---|---|---|
| FR-1 | `tests/test_health.c`: 12 tests (EP/BVA on damage and heal, hurt-timer decay through `ecs_progress`) | Pass |
| FR-1 (spec question) | `negative_damage_never_exceeds_max` | Pass (D2 fixed in LO4: damage <= 0 ignored) |
| FR-9 | `tests/test_arena.c`: 9 tests (boundaries around the 4 KB region, region chaining, exact-fit reuse, 500 randomised sizes with a fixed seed, free/reuse, zero size) | Pass |
| FR-9 (alignment) | `allocations_are_pointer_aligned` | Pass (D1 fixed in LO4) |
| FR-2, QA-4 | `tests/test_pistol.c`: 11-rule decision table, ammo conservation, fire rate at 30/60/144/240 FPS | Pass |
| FR-3 | `tests/test_withdrawal.c`: BVA at each threshold +/- eps, monotonicity sweep | Pass |
| FR-5 | `tests/test_game_outcome.c`: outcome decision table | Pass |
| FR-5 (defect) | `win_is_not_overturned_by_later_death` | Pass (D3 fixed in LO4: outcome latched) |
| FR-8 | `tests/test_map_layout.c`: counts, finite positions, no overlapping pickups | Pass |
| FR-4, FR-5 (timer) | `tests/test_collector.c`: EP on timer-active, BVA on expiry, pickup effects | Pass |
| FR-4 (reach) | `tests/test_physics.c` (integration, Jolt): reach boundary, `userData` mapping, self-ignore | Pass |
| FR-7 | `tests/test_enemy_fsm.c`: 6/6 transitions, self-loops, guard boundaries, full sequence | Pass |
| FR-10, FR-6 (physics) | `tests/test_physics.c`: dt clamp, spikes without tunnelling, 300 create/destroy cycles | Pass |
| FR-10 (defect) | `steps_this_frame_resets_when_no_step_runs` | Pass (D5 fixed in LO4) |
| FR-9 (out of memory) | `tests/test_arena_oom.c`: `malloc` fault injection (`-Wl,--wrap=malloc`), 3 tests | Pass (added in LO4, gap G6) |
| FR-5 (enemy gating) | `ai_active_only_while_playing_and_enabled` in `tests/test_enemy_fsm.c` | Pass (added in LO4, gap G3) |
| FR-4, FR-6 (physics API) | `tests/test_physics.c`: removed pickup not hittable, teleport on restart, interpolation alpha | Pass (added in LO4 after llvm-cov) |
| FR-5/6 (system), QA-4 (system) | Manual checklist S1-S5 in [LO3-results.md](LO3-results.md) section 4 | Pass (S3 failed at LO3 because of D3; passes after the LO4 fix) |
| QA-1 | S6 (3 runs) and S6b (10 runs) with `FRAME_LOG` + `tools/frame_stats.py` | **Fail** on the dev PC under heavy enemy load (worst p95 21.07 ms, D6) |
| QA-2 | Web build size | Pass (23.0 MB) |
| QR-1, QR-2 | [playtest-protocol.md](playtest-protocol.md), 2 participants | QR-1 pass (small sample); **QR-2 fail** (low-timer and damage cues) |
| QA-3 | Native and web builds made by hand; LO5 CI builds and runs the tests on Linux | Partly: the game itself isn't built in CI |

`RUN_XFAIL` in `tests/test.h` reports a known defect without failing the suite. If the
defect is later fixed, the test reports XPASS and fails, which forces this table to be
updated.

---

## 7. Portfolio draft: LO1 section

> **1.1 Range of requirements.** The requirements in `docs/LO1-requirements.md` cover
> functional correctness (HP arithmetic, pistol ammo and reload, withdrawal thresholds,
> cigarette pickup, enemy FSM), safety (the outcome cannot change once reached; the timer
> is frozen during the intro and while smoking; the level is winnable), liveness (automatic
> return to a playable state after win or death) and robustness (allocator, frame-time
> spikes). They also include measurable quality attributes (>= 60 FPS with p95 <= 16.7 ms,
> web download and heap limits, portability, fire-rate timing) and qualitative ones
> (learnability, feedback). They are grouped by four stakeholders: desktop player, web
> player, developers and judges.
>
> **1.2 Level of requirements.** Requirements are assigned to unit level (allocator, health
> maths, thresholds, spawn data), integration level (ECS systems interacting through flecs
> and Jolt: collector <-> health, enemy <-> physics <-> health) and system level (game-state machine,
> performance, platforms), following the system phases in `core/ecs.c`.
>
> **1.3 Test approaches.** Each requirement has a chosen technique and oracle:
> EP/BVA for HP clamping and stage thresholds, decision tables for the pistol, transition
> coverage for the enemy and game state machines, scenario-based negative tests for safety,
> randomised fixed-seed tests under sanitizers for the allocator, and statistical
> profiler-based measurement for performance. Approaches judged inappropriate are also
> stated (exhaustive input testing, pixel comparison). At LO1, `make test` already ran 17
> passing unit tests for FR-1 and FR-9.
>
> **1.4 Appropriateness.** The analysis is limited by the game's coupling to globals, raylib
> input and Jolt (addressed with link-time stubs and planned seams), by non-determinism
> (fixed seeds and scripted dt), by the lack of oracles for rendering and audio, and by
> hardware-dependent performance. Because there was no written specification, ambiguous
> rules were kept as expected failures rather than being assumed correct. Two of them have
> already exposed issues: misaligned arena allocations and negative damage healing past
> maximum HP. A third, a possible win->death outcome change, was found by inspection.
