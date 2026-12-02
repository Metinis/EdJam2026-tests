# LO1: Requirements Analysis and Test Strategy

**System under test:** *Friday the 13th*, a first-person survival game written in C23. It
uses raylib (graphics, input, sound), flecs (an entity component system, or ECS, which runs
the game systems each frame) and JoltC (physics). It runs on Windows, Linux and macOS, and in
the browser as a WebAssembly build on [itch.io](https://metinis.itch.io/friday13th).

**Rules of play.** After a 4.5 s intro the player has a pistol (13 rounds x 13 magazines)
and 100 HP in a courtyard with 26 enemies and 16 cigarettes. Picking up a cigarette (E)
heals 20 HP and resets a 30 s withdrawal timer; if the timer runs out the player dies.
Enemies chase and hit for 25 HP. Collect **13** cigarettes to win; at 0 HP you lose. After
either outcome the game restarts automatically.

I wrote these requirements for my game, grouped by who needs them (the stakeholders below).
Each one links to the code that implements it, so every test can be traced from the
requirement to the code. Paths are relative to `src/game/` unless noted.

---

## 1. Stakeholders

| Stakeholder | Cares about |
|---|---|
| **Player** (desktop) | Fair rules, responsive controls, smooth frame rate, a clear goal |
| **Web player** ([itch.io](https://metinis.itch.io/friday13th)) | Game loads quickly in a browser and runs on modest hardware |
| **Developers** (me and the jam team) | Changing one system without breaking another; quick to build and try changes |
| **Jam judges / course auditor** | The game can be finished, the rules work as described, and the build works every time |

## 2. Requirements by type

Types follow the LO1 tutorial: functional (correctness, safety, liveness, robustness),
measurable quality attributes, and qualitative requirements.

### 2.1 Functional: correctness

| ID | Level | Requirement | Implemented in |
|---|---|---|---|
| <a id="fr-1"></a>**FR-1** | Unit | Damage reduces HP and clamps at 0; healing adds HP, caps at `maxHealth`, and does nothing to a dead actor (HP <= 0). Damage <= 0 is invalid input and is ignored (decided in LO4 after defect [D2](LO3-results.md#d2): negative damage healed the player). Damage restarts the hurt-flash timer, which decays to 0. | [`character/health.c:9-47`](../src/game/character/health.c#L9-L47) |
| <a id="fr-2"></a>**FR-2** | Unit | Pistol starts with 13 rounds and 13 spare magazines. A shot needs ammo > 0 and cooldown <= 0 and costs one round; shots are >= 0.2 s apart. Reload is allowed only if `magCount > 0 && ammo < capacity`, and triggers automatically at 0 ammo. | [`weapons/pistol_logic.h:9-11`](../src/game/weapons/pistol_logic.h#L9-L11), [`weapons/pistol_logic.c:13-28`](../src/game/weapons/pistol_logic.c#L13-L28) |
| <a id="fr-3"></a>**FR-3** | Unit | Withdrawal stage is chosen by the fraction of the 30 s timer left: > 0.6 Calm, > 0.35 Craving, > 0.15 Tweaking, otherwise Hallucinating. | [`player/withdrawal_stage.h:16-18`](../src/game/player/withdrawal_stage.h#L16-L18), [`player/withdrawal_stage.c`](../src/game/player/withdrawal_stage.c) |
| <a id="fr-4"></a>**FR-4** | Integration | Picking up a cigarette adds 1 to the count, removes the pickup, resets the timer to 30 s, starts the smoking animation and heals 20 HP. | [`player/collector.c:16, 73-78`](../src/game/player/collector.c#L16) |
| <a id="fr-7"></a>**FR-7** | Integration | Enemy behaviour follows the state machine IDLE ->(sees player within 35 m)-> HURT (scream) -> CHASE ->(player closer than 2.2 m and within 1.2 m in height)-> ATTACK -> CHASE; it returns to IDLE after more than 6 s without line of sight. Being shot while IDLE -> CHASE; HP <= 0 -> the enemy is destroyed. | [`enemy/enemy.c:31, 105-131, 192-247`](../src/game/enemy/enemy.c#L31), [`enemy/enemy_fsm.h:16-19`](../src/game/enemy/enemy_fsm.h#L16-L19) |

### 2.2 Functional: safety ("bad things never happen")

| ID | Level | Requirement | Implemented in |
|---|---|---|---|
| <a id="fr-5"></a>**FR-5** | System | The withdrawal timer never runs during the intro, while smoking, or after the game has ended. Once a result (win/lose) is reached it cannot change, and the player cannot be damaged before play starts. | [`player/collector.c:65`](../src/game/player/collector.c#L65), [`core/game.c:306-308, 382`](../src/game/core/game.c#L306-L308), [`core/outcome.c`](../src/game/core/outcome.c) |
| <a id="fr-8"></a>**FR-8** | Unit (data) | The level is winnable: the map holds >= 13 cigarettes (it has 16) and exactly one player spawn. | [`core/map_spawns.c`](../src/game/core/map_spawns.c), [`player/collector.h:12`](../src/game/player/collector.h#L12) |

> *Analysis note ([FR-5](#fr-5)):* in the LO1 code, `enemySystem` did not check
> `gameIsPlaying()`, and the end-of-round check in `gameRun` tested death before victory.
> So a player who had just collected the 13th cigarette could still be hit during the
> end fade and shown "YOU DIED". This was a *suspected* defect found by reading the code.
> LO3 confirmed it (defect [D3](LO3-results.md#d3)) and LO4 fixed it.

### 2.3 Functional: liveness ("something good eventually happens")

| ID | Level | Requirement | Implemented in |
|---|---|---|---|
| <a id="fr-6"></a>**FR-6** | System | From every end state (win or death) the game returns to a fresh, playable state within about 3 s (the end fade and hold), with the same entity counts and the player at full HP. Repeated restarts must not leak resources (e.g. light slots, see the comment at [`core/game.c:413`](../src/game/core/game.c#L413)). | [`core/game.c:337-346, 382-396, 413`](../src/game/core/game.c#L337-L346) |

### 2.4 Functional: robustness

| ID | Level | Requirement | Implemented in |
|---|---|---|---|
| <a id="fr-9"></a>**FR-9** | Unit | The arena allocator (the game's own memory pool) returns writable, non-overlapping memory for any size (including 0 and > 4 KB region size), keeps earlier blocks intact when it chains new regions, and returns memory aligned for any type. | [`src/memory/arena.c`](../src/memory/arena.c) |
| <a id="fr-10"></a>**FR-10** | Integration | Physics stays stable when a frame is slow: the frame time (dt) is capped (0.1 s for gameplay, 0.25 s for physics) and physics runs in fixed 1/60 s steps, so a long frame never lets objects pass through walls or the floor. | [`core/game.c:356-357`](../src/game/core/game.c#L356-L357), [`core/physics.c:316-330`](../src/game/core/physics.c#L316-L330) |

### 2.5 Measurable quality attributes

| ID | Level | Attribute | Requirement (measurable form) | Measurement |
|---|---|---|---|---|
| <a id="qa-1"></a>**QA-1** | System | Performance | Native build averages >= 60 FPS, with 95th-percentile frame time <= 16.7 ms, on the reference machine (AMD Ryzen 5 2600, GTX 1070 Ti, 32 GB RAM, 240 Hz display, Windows 10) during a 60 s run along a fixed route. | Per-frame timing log (`FRAME_LOG`) summarised by `tools/frame_stats.py` (LO2 sec. 4) |
| <a id="qa-2"></a>**QA-2** | System | Resource use | Web download (`index.wasm` + `index.data`) <= 40 MB; runs inside the 128 MB initial wasm heap without growing during a full play-through. | File sizes after `make web`; browser memory profiler |
| <a id="qa-3"></a>**QA-3** | System | Portability | `make` succeeds with no build errors on Windows (MSYS2 UCRT64) and Linux, and `make web` succeeds with emscripten. | Build on each platform (LO5 CI only covers the Linux test build) |
| <a id="qa-4"></a>**QA-4** | Unit | Timing | Player shots are rate-limited to one every 0.2 s +/- one frame, whatever the frame rate. | Unit test on the fire-cooldown logic with variable dt |

### 2.6 Qualitative requirements

| ID | Level | Requirement | How it can be assessed |
|---|---|---|---|
| <a id="qr-1"></a>**QR-1** | System | Learnability: a new player understands the goal (find cigarettes, collect 13) within the first minute without external instructions. | Think-aloud playtests with 3-5 people plus a short questionnaire |
| <a id="qr-2"></a>**QR-2** | System | Feedback: damage, low timer and withdrawal stages are easy to notice (red flash, darkened screen edges, messages). | Playtest observations and questionnaire |

## 3. Requirement levels and system decomposition

The game is an ECS: its systems run in an order set in [`core/ecs.c:38-63`](../src/game/core/ecs.c#L38-L63). This
gives three natural levels.

| Level | What lives there | Requirements |
|---|---|---|
| **Unit** | Functions that only work on their inputs, and data: allocator, HP arithmetic, stage thresholds, pistol state, spawn table | [FR-1](#fr-1), [FR-2](#fr-2), [FR-3](#fr-3), [FR-8](#fr-8), [FR-9](#fr-9), [QA-4](#qa-4) |
| **Integration** | Game systems working together, run by flecs and using Jolt physics: collector <-> health <-> smoking <-> withdrawal; enemy AI <-> physics raycasts <-> health; physics stepping | [FR-4](#fr-4), [FR-7](#fr-7), [FR-10](#fr-10) |
| **System** | The whole game loop as the player experiences it, on each platform | [FR-5](#fr-5), [FR-6](#fr-6), [QA-1](#qa-1), [QA-2](#qa-2), [QA-3](#qa-3), [QR-1](#qr-1), [QR-2](#qr-2) |

Key places where systems connect (what integration tests should cover):

- **collector -> health:** pickup heals (`healthHeal`), and timer expiry kills (sets HP to 0).
- **enemy -> health:** an attack hit calls `healthDamage` at 55 % of the attack animation.
- **health / collector -> game:** `gameRun` reads HP and the cigarette count to decide the
  outcome and restart.
- **all -> physics:** pickups and line of sight use `physicsRaycast`; movement uses the
  fixed-step accumulator.

## 4. Test approach per requirement

| ID | Approach | Why it fits | Oracle |
|---|---|---|---|
| [FR-1](#fr-1) | Input groups (normal, edge, invalid) + boundary values (HP = 0, = max, damage = remaining HP, overkill, negative input) on a flecs world with no window | Simple arithmetic with clear groups of inputs; bugs in the limits hide at the boundaries | Expected values from the rule |
| [FR-2](#fr-2) | Decision table over (fire, reload, ammo, magCount, cooldown, animBusy) plus state-transition tests | Behaviour depends on combinations of conditions | Decision table |
| [FR-3](#fr-3) | Boundary values at 0.6 / 0.35 / 0.15 (just above, at, just below) | Limits are a common place for off-by-one bugs (`>` vs `>=`) | Thresholds in [FR-3](#fr-3) |
| [FR-4](#fr-4) | Integration test: flecs + Jolt world, cigarette placed in front of the player, fake input | Behaviour only exists when systems interact | Count, timer, HP, entity removed |
| [FR-5](#fr-5) | Scenario tests with a fixed clock: damage during the intro; enemy hit after the 13th pickup; smoking pauses the timer | Safety rules are about things that must never happen, so the tests try to make them happen | "Must never" assertions |
| [FR-6](#fr-6) | Tests built from the game's state machine (Intro -> Play -> Win/Lose -> Restart), covering every transition; a long run of N restarts (soak test) | Liveness is a property of the state machine; leaks show up only over many cycles | State reached in time; counts and resources stable |
| [FR-7](#fr-7) | State-transition testing (every arrow in the enemy state machine), in a physics world with no window and a scripted player position | The state machine is written out in the code, so covering every transition is a good measure of "enough" | State machine diagram |
| [FR-8](#fr-8) | Checks on the spawn table data (`SPAWNS[]`) | Cheap, gives the same result every run, and catches bad level edits | Counts |
| [FR-9](#fr-9) | Example tests plus random tests with a fixed seed; also run under sanitizers | The allocator accepts any size, and its bugs silently corrupt memory | Pattern written = pattern read; alignment check |
| [FR-10](#fr-10) | Feed in very long frame times; check the step count and that a falling object stays above the floor | Slow frames are hard to cause by playing but easy to fake in a test | The object never ends up inside or below the floor |
| [QA-1](#qa-1) | Repeated timed runs on a fixed route, collecting frame-time logs (`FRAME_LOG`); report the mean and p95 with spread | Performance is noisy, so it needs statistics over runs (links to LO4) | Thresholds above |
| [QA-2](#qa-2) | Measure build file sizes and peak heap after a scripted play-through | Directly measurable | Thresholds above |
| [QA-3](#qa-3) | Build on each platform; CI builds and runs the Linux tests | A build either succeeds or not, so it is easy to check | Build exit status |
| [QA-4](#qa-4) | Unit test with changing frame times | Given the frame times, the timing logic always gives the same result | 0.2 s +/- dt |
| [QR-1](#qr-1)/2 | Exploratory playtesting, think-aloud sessions, questionnaire | These can't be automated; people's judgement is the oracle | Questionnaire results |

**Approaches judged *not* appropriate:**

- Testing every possible input, or random input, on the full game: the possible inputs
  (mouse, keys, timing) are effectively endless, and for most frames there is no automatic
  way to know the right answer.
- Comparing screenshots: different GPUs and drivers draw slightly differently, so these
  tests break easily, and the visual effects are random on purpose (withdrawal lines, smoke).
- Automated checks for "fun" or "atmosphere" (QR-*): human evaluation only.

## 5. Appropriateness and limitations of the chosen approaches

- **The systems are hard to test on their own.** Most gameplay systems read the global
  `g_Ctx`, read raylib input directly (`IsKeyPressed`, `IsMouseButtonDown`) and cast rays
  through Jolt. To unit test them, the rules need moving into seams (small functions the
  tests can call directly), and the drawing calls need fake versions (link-time stubs,
  already used in [`tests/stubs_render.c`](../tests/stubs_render.c)). For example, the pistol rules can move into a
  `pistolTick(...)` function. Without seams, [FR-2](#fr-2)/[FR-3](#fr-3)/[FR-7](#fr-7) could only be tested at
  integration level, where a failure is harder to pin down. (LO2 and LO3 added these seams.)
- **Randomness.** Withdrawal lines, enemy timing and smoke use raylib's `GetRandomValue`,
  and the frame time (dt) varies. Tests must fix the random seed and use set frame times, or
  the results change between runs.
- **No automatic check for some output.** Graphics, sound and animation blending have no
  practical automatic oracle, so tests can only check the
  values that drive them (e.g. `hurtTimer`), not what the player sees or hears.
- **Performance depends on the machine.** [QA-1](#qa-1) results only hold for the reference
  machine and a set route. Real players' hardware and browsers vary. With vsync on, the spare time in each frame is hidden, and the F2
  profiler turns vsync off, which changes what is being measured.
- **The same person wrote the requirements, the code and the tests.** A rule I
  misunderstood could end up in all three. Where a rule was unclear (negative damage; win
  vs. death priority in [FR-5](#fr-5)), I recorded it as an expected-fail test and then decided the
  rule on purpose, instead of assuming the code was right.
- **Qualitative requirements** depend on a small playtest sample, so the evidence is
  only a rough guide.
- **The gameplay numbers were picked during the jam, not worked out.** This covers the
  0.2 s between shots, 13-round magazines, 25 damage, the 30 s timer and the stage
  limits. For example, 0.2 s means 5 shots a second, so an enemy with 100 HP dies in 4
  hits. The tests check that the code follows these numbers. Only the playtest
  ([question Q6](playtest-protocol.md), "the controls felt responsive") tells us if
  they feel right.
  The tests read each number from its named constant (e.g. `PISTOL_FIRE_INTERVAL`), so
  the numbers here are just the current values and can be changed without breaking
  the tests. The one exception is `init_matches_spec`, which checks the 13 x 13 from
  [FR-2](#fr-2) on purpose.

## 6. Traceability

Commands to run each test are in [README.md](README.md). The Status column refers to
later work: **D** = a defect found in testing (LO3), **G** = a gap in the testing (LO4),
**S** = a manual system check (LO3). Click an ID to see it.

| Requirement | Test | Status |
|---|---|---|
| [FR-1](#fr-1) | [`tests/test_health.c`](../tests/test_health.c): 13 tests (normal, edge and invalid values for damage and heal, including negative HP, hurt-timer decay through `ecs_progress`) | Pass |
| [FR-1](#fr-1) (requirement gap) | `negative_damage_never_exceeds_max` | Pass ([D2](LO3-results.md#d2) fixed in LO4: damage <= 0 ignored) |
| [FR-9](#fr-9) | [`tests/test_arena.c`](../tests/test_arena.c): 9 tests (sizes around the 4 KB region size, chained regions, a block that exactly fills a region, 500 random sizes with a fixed seed, free and reuse, size 0) | Pass |
| [FR-9](#fr-9) (alignment) | `allocations_are_pointer_aligned` | Pass ([D1](LO3-results.md#d1) fixed in LO4) |
| [FR-2](#fr-2), [QA-4](#qa-4) | [`tests/test_pistol.c`](../tests/test_pistol.c): 11-rule decision table, no rounds lost or created, fire rate at 30/60/144/240 FPS | Pass |
| [FR-3](#fr-3) | [`tests/test_withdrawal.c`](../tests/test_withdrawal.c): values just above, on and below each threshold, and a check that the stage never gets milder as the timer drops | Pass |
| [FR-5](#fr-5) | [`tests/test_game_outcome.c`](../tests/test_game_outcome.c): outcome decision table | Pass |
| [FR-5](#fr-5) (defect) | `win_is_not_overturned_by_later_death` | Pass ([D3](LO3-results.md#d3) fixed in LO4: outcome latched) |
| [FR-8](#fr-8) | [`tests/test_map_layout.c`](../tests/test_map_layout.c): counts, finite positions, no overlapping pickups | Pass |
| [FR-4](#fr-4), [FR-5](#fr-5) (timer) | [`tests/test_collector.c`](../tests/test_collector.c): timer on/off cases, values around expiry, pickup effects | Pass |
| [FR-4](#fr-4) (reach) | [`tests/test_physics.c`](../tests/test_physics.c) (integration, Jolt): reach boundary, `userData` mapping, self-ignore | Pass |
| [FR-7](#fr-7) | [`tests/test_enemy_fsm.c`](../tests/test_enemy_fsm.c): all 6 transitions, inputs that must not change the state, values just inside and outside each limit, one full encounter | Pass |
| [FR-10](#fr-10), [FR-6](#fr-6) (physics) | [`tests/test_physics.c`](../tests/test_physics.c): frame-time cap, slow frames without objects passing through the floor, 300 create/destroy cycles | Pass |
| [FR-10](#fr-10) (defect) | `steps_this_frame_resets_when_no_step_runs` | Pass ([D5](LO3-results.md#d5) fixed in LO4) |
| [FR-9](#fr-9) (out of memory) | [`tests/test_arena_oom.c`](../tests/test_arena_oom.c): makes `malloc` fail on purpose (fault injection, `-Wl,--wrap=malloc`), 3 tests | Pass (added in LO4, gap [G6](LO4-evaluation.md#g6)) |
| [FR-5](#fr-5) (enemies idle outside play) | `ai_active_only_while_playing_and_enabled` in [`tests/test_enemy_fsm.c`](../tests/test_enemy_fsm.c) | Pass (added in LO4, gap [G3](LO4-evaluation.md#g3)) |
| [FR-4](#fr-4), [FR-6](#fr-6) (physics API) | [`tests/test_physics.c`](../tests/test_physics.c): removed pickup not hittable, teleport on restart, interpolation alpha, invalid body handles, turning a body off and on, `physicsOptimize` | Pass (added in LO4 after coverage showed these paths never ran) |
| [FR-5](#fr-5)/6 (system), [QA-4](#qa-4) (system) | Manual checklist [S1](LO3-results.md#s1)-S5 in [LO3-results.md](LO3-results.md) section 4 | Pass ([S3](LO3-results.md#s3) failed at LO3 because of [D3](LO3-results.md#d3), the win-turns-into-death bug; passes after the LO4 fix) |
| [QA-1](#qa-1) | [S6](LO3-results.md#s6) (3 runs) and [S6b](LO3-results.md#s6b) (10 runs) with `FRAME_LOG` + [`tools/frame_stats.py`](../tools/frame_stats.py) | **Fail** on the dev PC with many enemies chasing the player (worst p95 21.07 ms, [D6](LO3-results.md#d6)) |
| [QA-2](#qa-2) | Web build size | Partly: the 23.0 MB download passes; the 128 MB heap clause was not measured |
| [QR-1](#qr-1), [QR-2](#qr-2) | [playtest-protocol.md](playtest-protocol.md), 2 participants | [QR-1](#qr-1) partly shown (T1 not timed); **[QR-2](#qr-2) fail** (low-timer and damage cues) |
| [QA-3](#qa-3) | CI builds the game for Linux and the web on every push (LO5); Windows is built by hand | Pass for Linux and web (the first CI build found [D8](LO3-results.md#d8), now fixed); Windows by hand |

`RUN_XFAIL` in [`tests/test.h`](../tests/test.h) marks a test for a known bug (an expected
failure, XFAIL): it fails without failing the whole suite. If the bug is later fixed, the
test passes unexpectedly (XPASS) and fails the suite, which forces this table to be updated.
