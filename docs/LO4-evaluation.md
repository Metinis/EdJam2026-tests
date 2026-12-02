# LO4: Evaluating the Limitations of the Testing Process

> **IDs:** QA-1 frame time (p95 <= 16.7 ms), QA-2 download size, QA-3 portability, QA-4 fire rate, QR-1 easy to learn, QR-2 clear feedback. All IDs (FR, G, D, U, S, R, C): [README.md](README.md#id-key).

This builds on [LO3-results.md](LO3-results.md). It lists the **gaps** in the testing and
what was done about each one (section 1), sets a **target** for each kind of testing
(section 2), and compares what was reached (section 3), using statistics where the evidence
is a sample (performance, reliability). Section 4 says what it would take to close the rest.

The evaluation ran in two rounds:
1. **Round 1:** the four open defects ([D1](LO3-results.md#d1), [D2](LO3-results.md#d2), [D3](LO3-results.md#d3), [D5](LO3-results.md#d5)) were fixed and re-tested, giving a
   "target missed -> fixed -> re-measured" loop for the defect target.
2. **Round 2:** the gaps that were small enough for a coursework project were closed
   ([G3](#g3), [G5](#g5), [G6](#g6), plus test additions prompted by the new measurements) or reduced ([G8](#g8)). Larger ones are
   kept as documented limitations, with reasons.

Commands and output snapshots: [README.md](README.md). Performance statistics come from
`python tools/frame_stats.py perf/route_*.csv --spikes 6`.

## 1. Gaps and omissions in the testing process (4.1)

| # | Gap (as found) | Consequence | Status after round 2 |
|---|---|---|---|
| <a id="g1"></a>G1 | **The code that connects the seams to the game (wiring) is untested.** E.g. the inputs `pistolSystem` passes to `pistolTick` | A wrong argument (e.g. ignoring `mouseLocked`) passes every automated test | **Accepted limitation.** Testing whole game systems would need fake keyboard and mouse input and most of the game linked into the tests: too big for this project. Partly covered by the LO5 review of the call sites and by [S1](LO3-results.md#s1)-S5 in play |
| <a id="g2"></a>G2 | **No way to fake player input**, so system tests can't be automated | [S1](LO3-results.md#s1)-S6 are manual | **Accepted limitation.** Needs a replay system. [S1](LO3-results.md#s1)-S6 are written as step-by-step checklists with recorded results |
| <a id="g3"></a>G3 | **Enemies didn't check `gameIsPlaying()`** | Enemies could hit during the intro or end screen | **Closed.** New `enemyAIActive()` rule (decision-table test); `enemySystem` idles enemies when it is false |
| <a id="g4"></a>G4 | **Performance measured on one machine**, 3 hand-played runs | Low confidence in [QA-1](LO1-requirements.md#qa-1); nothing known about low-end PCs or the browser | **Done on the dev PC, and it overturned the pass.** 10 runs (section 3.3) show [QA-1](LO1-requirements.md#qa-1) **fails** under enemy load (worst p95 21.07 ms, [D6](LO3-results.md#d6)). Low-end PCs and the browser still need other hardware |
| <a id="g5"></a>G5 | **No coverage of real game systems** | Coverage known only for the seams | **Measured for `physics.c` only;** no other game system is measured. `make coverage-integration` measures our own `physics.c` with clang's llvm-cov. clang is needed only because the test links the C++ Jolt library, which gcc can't build here. The result led to 7 new tests, which took `physics.c` from 58.1% to 72.95% of lines (section 3) |
| <a id="g6"></a>G6 | **Out-of-memory paths untested** (mutant A6 survived) | Unknown behaviour when memory runs out | **Closed.** [`tests/test_arena_oom.c`](../tests/test_arena_oom.c) makes `malloc` fail on purpose (`-Wl,--wrap=malloc`). A6 is now killed, and the arena reaches 100% of the branches that can run |
| <a id="g7"></a>G7 | **Sanitizers never ran** (no runtime on MinGW) | Memory bugs and undefined behaviour could go unseen, e.g. the off-by-one loop mutant in section 3.2 | **Addressed in LO5:** `make test-san` is CI stage 2 (Linux, clang). Demo (b) shows it catching a bug that plain tests miss ([LO5-review-ci.md](LO5-review-ci.md) section 4) |
| <a id="g8"></a>G8 | **Planted bugs chosen by hand** | The score reflects my own idea of likely bugs | **Reduced, not closed.** `make mutation-auto` tries every comparison swap (120 mutants), but it has no `&&`/`||`, arithmetic, constant or deleted-line mutants, so the bias is smaller but not gone. 6 survivors showed real test gaps (no test used a value far past a limit, negative HP or more than 13 cigarettes); 5 new tests now kill them |
| <a id="g9"></a>G9 | **No usability testing** | [QR-1](LO1-requirements.md#qr-1)/2 unchecked | **Partly closed.** [playtest-protocol.md](playtest-protocol.md) run with **2** people (target 3-5). [QR-1](LO1-requirements.md#qr-1) partly shown (Q1 median 4.5, but T1 was not timed); **[QR-2](LO1-requirements.md#qr-2) not met** (Q3 3.5, Q4 2.5). Found [U1](LO3-results.md#u1)-U5 and confirmed [D6](LO3-results.md#d6) separately |
| <a id="g10"></a>G10 | **No CI** | Bugs that come back are only caught when someone runs the tests | **Addressed in LO5:** [`.github/workflows/ci.yml`](../.github/workflows/ci.yml) runs the unit tests, sanitizers and a mutation check (>= 90%) on every push, and builds the game for Linux (then runs the integration tests) and the web |

## 2. Target levels (4.2)

Targets are set by **risk** and by what is **realistic** for a small game that is shipped
publicly but isn't safety-critical. They're the levels I'd expect in production, set
before looking at what was reached here.

| Area | Target | Why this level |
|---|---|---|
| Requirement coverage | Every FR has an automated test; every system-level FR also has a scripted manual test | Untested requirements give no evidence at all |
| Structural, seams | 100% of the branches that can run | Small pure functions: anything less means an unchecked rule |
| Structural, game systems | >= 70% line coverage | Rendering and audio code has no automatic way to check it, so 100% would be wasted effort |
| Fault detection | Mutation score >= 90%, excluding equivalent mutants, for both the hand-picked and the systematic set | Shows whether the tests notice faults; LO3 showed coverage alone can't (mutant A1) |
| State machine | 100% transition coverage | The state machine is small and explicit, so every edge is cheap to cover |
| Defects | 0 open **high**-severity defects at release | [D3](LO3-results.md#d3) (wrong result shown) and [D5](LO3-results.md#d5) (likely jitter) are high; [D1](LO3-results.md#d1) and [D2](LO3-results.md#d2) are low |
| [FR-6](LO1-requirements.md#fr-6) reliability | 300 create/destroy cycles of the physics world with no failure (soak test) | A restart happens every round. The cycles repeat the same steps, so they find leaks and crashes but are not independent samples of real restarts, and give no failure probability |
| [QA-1](LO1-requirements.md#qa-1) performance | p95 frame time <= 16.7 ms on **low-end** hardware **and** in the browser, measured precisely: 95% confidence interval on p95 within +/- 0.5 ms | Players notice p95 stutter more than the mean. A confidence-interval target makes "pass" mean something with few runs. Stricter than [QA-1](LO1-requirements.md#qa-1) in LO1 (reference machine only), because the web-player stakeholder uses modest hardware |
| [QA-2](LO1-requirements.md#qa-2) download | <= 40 MB for the web build. The LO1 heap clause (stay inside the 128 MB initial heap) has no target here because it was never measured | [itch.io](https://metinis.itch.io/friday13th) players on slow connections |

## 3. Achieved vs. target (4.3)

| Area | Achieved | Met? | Explanation |
|---|---|---|---|
| Requirement coverage | [FR-1](LO1-requirements.md#fr-1)...FR-10 automated, except [FR-6](LO1-requirements.md#fr-6) at full-game level; [S1](LO3-results.md#s1)-S6 written as checklists and run | **Mostly** | [FR-6](LO1-requirements.md#fr-6)'s game-state restart is manual ([G2](#g2)); its physics part is automated (300 cycles) |
| Structural, seams | 100% of reachable branches in the 7 rule files | **Yes** | Arena's 2 untaken branches can't happen (LO2 sec. 6); [`enemy_fsm.c`](../src/game/enemy/enemy_fsm.c) misses only a `return` after a `switch` that already covers every case. [`health.c`](../src/game/character/health.c)'s HUD code is not tested: it runs in the game, but the tests replace its drawing with fakes |
| Structural, game systems | [`physics.c`](../src/game/core/physics.c): **72.95% lines**, 88.6% functions, 56% branches. Before: 58.1% lines (first run), then 65.2% after round 2 | **Partly** (one file) | Only `physics.c` was measured, so the target is met for one file, not for the game systems as a whole, and the ECS system functions inside it are at 0% (below). 7 tests added: body removal ([FR-4](LO1-requirements.md#fr-4)), teleport ([FR-6](LO1-requirements.md#fr-6)), interpolation alpha ([D5](LO3-results.md#d5)), impulses, invalid body handles, turning a body off and on (noclip), and `physicsOptimize` (after level load). What is still missed is the code that connects physics to the game systems (`physicsStepSystem`, `updatePhysicsECS`, `destroyPhysicsEntity`; the [G1](#g1) limitation), the map-mesh loader, and `physicsAddForce`, which the game never calls |
| Mutation, hand-picked | **46/47 = 97.9%** (round 1: 45/47) | **Yes** | The out-of-memory test now kills A6. Only P10 survives, and it is equivalent |
| Mutation, systematic (every comparison swapped) | **101/120 = 84.2% raw**; **101/112 = 90.2%** excluding 8 equivalent mutants. First run: 95/120 | **Yes** | See section 3.2 |
| State-machine transitions | 6/6, plus the new AI-gating decision table | **Yes** | |
| Defects | **Before:** 2 high + 2 low open. **After:** 0 open | **Yes, after fixing** | Section 3.1 |
| [FR-6](LO1-requirements.md#fr-6) reliability | 300 create/destroy cycles, 0 failures (soak test) | **Yes** (physics layer) | No failure probability is claimed (section 2). Full restarts were checked by hand ([S1](LO3-results.md#s1)/S2) |
| [QA-1](LO1-requirements.md#qa-1) threshold | 10 runs: mean 5.44 ms (95% CI +/- 0.68), p95 **12.00 ms** (+/- 3.95). **Worst-run p95 21.07 ms** (run 3), 20.73 ms (run 7). The 3-run result was p95 8.00 ms | **No**: 2 of 10 runs fail (exact binomial 95% interval 3-56%) | Fails only when many enemies chase the player in the open area ([D6](LO3-results.md#d6)); section 3.3 |
| [QA-1](LO1-requirements.md#qa-1) confidence | A t-interval of +/- 3.95 ms on p95 from 10 runs, against a target of +/- 0.5 ms | **No** | The interval itself is not trustworthy: the 10 p95s form two groups by enemy count, so they are not one normal sample (section 3.3) |
| [QA-1](LO1-requirements.md#qa-1) hardware | One PC: AMD Ryzen 5 2600, GTX 1070 Ti, 32 GB RAM, 240 Hz display, Windows 10 | **No** | [G4](#g4) |
| [QA-2](LO1-requirements.md#qa-2) download | **23.0 MB** download; heap not measured | **Partly** | The download meets its target and is now checked by CI on every push (fails above 40 MB); the 128 MB heap clause from LO1 was never measured |
| [QR-1](LO1-requirements.md#qr-1) learnability | Q1 (understood the goal) scored 4.5 of 5; time to understand the goal (T1) looked quick but wasn't timed; 2 players | **Partly shown** | The pass rule also needs median T1 <= 60 s, and T1 wasn't timed. Spawning facing a pickup seems to teach the goal |
| [QR-2](LO1-requirements.md#qr-2) feedback | Damage noticed (Q3) 3.5, low timer noticed (Q4) 2.5, effects clear (Q5) 5, out of 5; both knew why the round ended; 2 players | **No** | Low-timer and damage cues too weak ([U4](LO3-results.md#u4), [U5](LO3-results.md#u5)) |

### 3.1 Defects: missed -> fixed -> re-measured

| ID | Severity | Fix | Evidence |
|---|---|---|---|
| [D1](LO3-results.md#d1) | Low | `Region.data` is `alignas(max_align_t)` and sizes are rounded up. Also added `malloc` NULL checks, now tested by fault injection | Alignment test over 8 sizes passes; regression mutant R1 killed |
| [D2](LO3-results.md#d2) | Low | Requirement clarified: damage <= 0 is invalid and ignored | 2 tests pass; regression mutant R2 killed |
| [D3](LO3-results.md#d3) | High | `gameOutcomeLatch` keeps the first result until restart. Enemies are also now idle once the round has ended ([G3](#g3)) | Latch tests pass; regression mutants R3 and R4 killed. **[S3](LO3-results.md#s3) re-tested in play: stays "YOU WIN"** |
| [D5](LO3-results.md#d5) | High | `physicsStep` resets `stepsThisFrame` on every call | Passes against real Jolt, plus a new interpolation-alpha test |

When the fixes went in, the old expected-fail tests reported **XPASS** and failed the
build until they were promoted to normal tests.

### 3.2 What the systematic mutants showed

The first systematic run (`make mutation-auto`) scored only **79.2%**, much lower than the hand-picked 95.7% (45/47 in round 1), which confirms
[G8](#g8): my hand-picked mutants were biased towards bugs my tests already expected. The
25 survivors were classified as follows.

| Class | Count | Example | Action |
|---|---|---|---|
| **Real test gap** | 6 | `in.dy < HEIGHT` -> `!=` survived: tests only used values at or just below the limit, never far above it | **5 tests added** (player far above, far out of reach, negative HP in the outcome rule and in `healthHeal`, > 13 cigarettes). All 6 now killed. The `healthHeal` one (`health <= 0` -> `==`) was first counted as equivalent; FR-1 says "HP <= 0", so negative HP is in the spec and it is a real gap |
| **Equivalent** | 8 | Value ranges (5): ammo, magazines and cooldown never go below 0, and ammo never goes above `magCapacity` (e.g. `p->cooldown <= 0` -> `== 0`, `ammo < magCapacity` -> `!=`). Enum values (2): `OUTCOME_NONE` and `ENEMY_IDLE` are 0, the smallest value. Loop (1): `i < n` -> `i != n` in a loop that counts up by 1 | None. The value ranges hold only while every write keeps them, which the LO5 review checks (C2) |
| **In code the unit tests don't run** | 10 | `healthHudSystem` loop and alpha check | None. This HUD code runs in the game but is not tested: the tests replace its drawing with fakes, and drawing has no automatic oracle |
| **Needs a sanitizer** | 1 | `i < it->count` -> `<=`: an out-of-bounds write the tests can't observe | [G7](#g7): `make test-san` in CI |

### 3.3 Performance data and the 10-run procedure

In the first 3 runs ([S6](LO3-results.md#s6)), the spike analysis (`--spikes`) showed that the **shadow pass**
took most of the time in every slow frame:
- 10-16 ms on the slowest frames, against a typical 0.1 ms.
- Its per-run median varies (0.10 / 2.39 / 0.96 ms).
- Slow frames cluster in short time windows (around 57 s in run 1, 20-23 s in run 2,
  around 51 s in run 3).

Frame cost therefore depends on where the player is, and the route explains most of the
difference between runs.

Procedure used on the dev PC:
1. Write down one ~60 s route (spawn -> courtyard -> 3 pickups -> back) and follow it.
2. Run `FRAME_LOG=perf/route_N.csv bin/game` for N = 1...10.
3. Run `python tools/frame_stats.py perf/route_*.csv --spikes 6`.

**Result ([S6b](LO3-results.md#s6b)).** The 10 runs overturned the 3-run pass.
- In 8 runs p95 was 4.4-14.0 ms, but run 3 reached 21.07 ms and run 7 reached 20.73 ms
  (11.9% of frames over budget).
- In both failing runs many enemies chased the player in the open area, and both playtesters
  reported the same drops.
- Over all 177,268 frames (after the 5 s skip), the 3,211 over-budget frames spend
  **15.5 ms in the shadow pass** (1.9 ms in normal frames), 4.0 ms in the world pass
  (0.7 ms) and 2.2 ms in CPU/unprofiled work (0.9 ms).
- Most of the extra cost of many animated enemies is in the shadow map; work outside the
  render passes (AI, physics and the rest) adds only about 1.3 ms. This is defect
  [D6](LO3-results.md#d6). The LO5 review later found a likely cause ([R1](LO5-review-ci.md#r1)): each enemy is animated 5
  times per frame.
- 6 runs have one ~900 ms frame, always in the last 2 s of the log, when the window is
  being closed. One frame per run doesn't change p95, so these frames are ignored.

**Effect on the method.** The 3-run "pass" was wrong, and without the confidence target in
section 2 I would not have repeated it. The 10 p95 values are not one sample: 8 runs sit at
4.4-14.0 ms and 2 at about 21 ms, depending on how many enemies chased the player, which a
hand-played route doesn't control. A t-interval assumes independent, roughly normal values
from one distribution, so the +/- 3.95 ms interval (standard deviation 5.5 ms) should not be
trusted. A plainer and more honest summary is
that 2 of 10 runs failed (exact binomial 95% interval 3-56%). The fix is to control the
enemy count (spawn 0, 5 and 10 enemies with G and hold a fixed view) and measure each level
separately; more uncontrolled runs would not help. Run lengths of 63-123 s also show that
the route wasn't followed strictly.

## 4. What it would take to reach the remaining targets (4.4)

| Gap | Action | Effort | Closes |
|---|---|---|---|
| [D6](LO3-results.md#d6) | First confirm the likely cause from LO5 [R1](LO5-review-ci.md#r1) with the A/B run described there. Then animate each enemy once per frame and reuse the result for every shadow layer. Other options: skip far enemies in the shadow pass, or cap how many enemies chase at once. Then re-measure | ~0.5-1 day (design decision) | [QA-1](LO1-requirements.md#qa-1) threshold |
| [G4](#g4) | Re-measure [QA-1](LO1-requirements.md#qa-1) controlled by enemy count (0/5/10 enemies, fixed view, 5 runs each) | ~30 min | [QA-1](LO1-requirements.md#qa-1) confidence, per load level |
| [G4](#g4) | Repeat on a low-end laptop and in the browser build | ~1 h, needs hardware | [QA-1](LO1-requirements.md#qa-1) hardware |
| [U4](LO3-results.md#u4), [U5](LO3-results.md#u5) | Low-timer cue (sound or pulsing bar), stronger hit flash, heal flash on pickup ([U1](LO3-results.md#u1)), "hold to fire" hint ([U2](LO3-results.md#u2)) | ~2-3 h | [QR-2](LO1-requirements.md#qr-2) |
| [G9](#g9) | Repeat the playtest with 1-3 more people (T1 timed), after the U-fixes | ~1 h | [QR-1](LO1-requirements.md#qr-1)/2 confidence |
| [G1](#g1), [G2](#g2) | A way to fake and replay player input; tests of whole systems (`pistolSystem`, `collectorSystem`); automated [S1](LO3-results.md#s1)-S6 | ~2 days | Wiring faults and automated system tests. **Judged out of scope** for this project; the review in LO5 covers the call sites instead |
