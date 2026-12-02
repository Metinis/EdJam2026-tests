# Software Testing portfolio: evidence

This folder has the evidence for my 3-page portfolio
([portfolio/portfolio.tex](portfolio/portfolio.tex)).

The game being tested is *Friday the 13th*, a first-person game written in C. It uses
raylib for graphics and sound, flecs to run the game systems each frame, and Jolt for
physics. You can play it on [itch.io](https://metinis.itch.io/friday13th).

**How to read it:** start with the portfolio, then open the document for the learning
outcome (LO) you want to check. IDs such as FR-1, D3 or G4 are links to where they are
explained. The [ID key](#id-key) below lists what each one means.

## Documents

| LO | Document | What it covers |
|---|---|---|
| 1 | [LO1-requirements.md](LO1-requirements.md) | The requirements, who needs them, how each is tested, and a table linking each one to its tests (section 6) |
| 2 | [LO2-test-plan.md](LO2-test-plan.md) | The test plan in order of risk, the changes that made the game testable, and the tools that measure it |
| 3 | [LO3-results.md](LO3-results.md) | The testing techniques used, how "enough testing" was judged, the results, the bugs found and the manual checks |
| 4 | [LO4-evaluation.md](LO4-evaluation.md) | What the testing missed, the targets I set, what was reached, and the performance numbers |
| 5 | [LO5-review-ci.md](LO5-review-ci.md) | The code review (checklist and findings) and the automatic test pipeline (CI) |
| - | [playtest-protocol.md](playtest-protocol.md) | How the playtest was run and what players said |

## Raw results

| File | What it is | Made by |
|---|---|---|
| [coverage-unit.txt](coverage-unit.txt) | Which lines and branches the unit tests ran | `make coverage-unit` |
| [coverage-integration.txt](coverage-integration.txt) | The same for the physics code, run by the integration tests | `make coverage-integration` |
| [mutation.txt](mutation.txt) | 47 small bugs I planted by hand, and whether the tests caught each one | `make mutation` |
| [mutation-auto.txt](mutation-auto.txt) | 120 planted bugs made by swapping every comparison (`<`, `<=`, `==`, ...) | `make mutation-auto` |
| [../perf/](../perf/) | Frame-time logs from the performance runs | `FRAME_LOG=perf/route_1.csv bin/game` |
| [ci-demo/](ci-demo/) | The three planted faults used to show CI catching them | - |
| [evidence/ci/](evidence/ci/) | Screenshots of the CI runs | - |

## ID key

Each requirement is explained in full in [LO1-requirements.md](LO1-requirements.md)
section 2.

| ID | Meaning |
|---|---|
| [FR-1](LO1-requirements.md#fr-1) | Health: damage and healing |
| [FR-2](LO1-requirements.md#fr-2) | Pistol ammo, fire rate and reload |
| [FR-3](LO1-requirements.md#fr-3) | Withdrawal stages from the timer |
| [FR-4](LO1-requirements.md#fr-4) | Picking up a cigarette |
| [FR-5](LO1-requirements.md#fr-5) | A result can't change once shown; the timer is paused during the intro |
| [FR-6](LO1-requirements.md#fr-6) | The game always restarts cleanly |
| [FR-7](LO1-requirements.md#fr-7) | How enemies behave (idle, chase, attack) |
| [FR-8](LO1-requirements.md#fr-8) | The level can be won |
| [FR-9](LO1-requirements.md#fr-9) | The memory allocator is safe |
| [FR-10](LO1-requirements.md#fr-10) | Physics stays stable when a frame is slow |
| [QA-1](LO1-requirements.md#qa-1) | Frame time: 95% of frames take 16.7 ms or less (60 fps) |
| [QA-2](LO1-requirements.md#qa-2) | Web download is 40 MB or less |
| [QA-3](LO1-requirements.md#qa-3) | Builds on Windows, Linux and the web |
| [QA-4](LO1-requirements.md#qa-4) | At most one shot every 0.2 s, at any frame rate |
| [QR-1](LO1-requirements.md#qr-1) | Easy to learn: the goal is clear within the first minute |
| [QR-2](LO1-requirements.md#qr-2) | Clear feedback for damage, low timer and stages |

Other IDs:

| Letter | Meaning | Listed in |
|---|---|---|
| **D** | A bug found by testing | [LO3](LO3-results.md#d1) section 3.3 |
| **U** | A usability problem found in the playtest | [LO3](LO3-results.md#u1) section 3.3 |
| **S** | A manual check of the whole game | [LO3](LO3-results.md#s1) section 4 |
| **G** | A gap in the testing | [LO4](LO4-evaluation.md#g1) section 1 |
| **R** | A finding from the code review | [LO5](LO5-review-ci.md#r1) section 1.3 |
| **C** | An item on the review checklist | LO5 section 1.2 |

## Terms

| Term | Meaning |
|---|---|
| Seam | A game rule moved out of a system into a small function that tests can call directly, e.g. `pistolTick` |
| Wiring | The code in a game system that passes inputs into a seam |
| Oracle | How a test knows the right answer |
| Mutant | A copy of the code with one small bug planted on purpose; a test that fails on it "kills" it |
| Equivalent mutant | A mutant that can never behave differently from the real code, so no test can kill it |
| XFAIL / XPASS | A test marked as failing because of a known bug / such a test that starts passing |
| Infeasible branch | A branch that can't be taken in working code |
| p95 | The frame time that 95% of frames stay under |
| Confidence interval | The range a measured value is likely to lie in. "CI" on its own means the test pipeline |
| Sanitizers (ASan, UBSan) | Compiler options that stop the program on memory errors or undefined behaviour |

## Running everything

Run these from the repo root (Windows: in an MSYS2 UCRT64 shell). More detail is in
[tests/README.md](../tests/README.md).

| Command | What it does |
|---|---|
| `make test` | Runs the 91 unit tests (no window or GPU needed) |
| `make test-integration` | Runs the 16 tests that use the real physics engine (run `make libs` once first) |
| `make test-san` | Runs the unit tests with memory and undefined-behaviour checks (Linux only) |
| `make coverage-unit`, `make coverage-integration` | Makes the coverage reports |
| `make mutation`, `make mutation-auto` | Plants bugs and checks the tests catch them; `make mutation` fails below 90% |
| `FRAME_LOG=perf/x.csv bin/game`, then `python tools/frame_stats.py perf/*.csv` | Logs frame times while you play, then summarises them |

## CI runs (GitHub Actions)

| Run | Commit | Result |
|---|---|---|
| [lo5 #1](https://github.com/Metinis/EdJam2026-tests/actions/runs/45896933917) | `dd69e65` | All three checks passed |
| [demo (a)](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897781033) | `9d5dbdc` | Unit tests failed, as planned (bug [D3](LO3-results.md#d3) put back) |
| [demo (b)](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897787964) | `9c7a277` | Only the memory checks failed (allocation one byte too small) |
| [demo (c)](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897794968) | `d09dadc` | Only the mutation check failed (score fell to 85.1%) |
| [game builds](https://github.com/Metinis/EdJam2026-tests/actions/runs/46892589482) | `794679d` | All five jobs passed, including the Linux and web game builds and the integration tests (after fixing [D8](LO3-results.md#d8), which their first run found) |
