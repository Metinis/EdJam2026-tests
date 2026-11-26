# Software Testing portfolio: evidence index

This is the evidence behind the 3-page portfolio ([portfolio/portfolio.tex](portfolio/portfolio.tex)).
The software under test is *Friday the 13th*, a C23 first-person game built on raylib, the
flecs ECS and Jolt physics. Every number below can be reproduced from the repo root.

| LO | Main document | Key evidence |
|---|---|---|
| 1 Requirements | [LO1-requirements.md](LO1-requirements.md) | FR-1...10, QA-1...4, QR-1/2 by stakeholder and level; technique per requirement; traceability table (section 6) |
| 2 Test plan + instrumentation | [LO2-test-plan.md](LO2-test-plan.md) | Risk-ranked plan, V-model, omissions; seams, link-time stubs, `tests/test.h` (XFAIL), gcov, sanitizers, `FRAME_LOG` profiler CSV |
| 3 Techniques, coverage, yield | [LO3-results.md](LO3-results.md) | Technique table, adequacy criteria, coverage ([coverage.txt](coverage.txt), [coverage-integration.txt](coverage-integration.txt)), mutation ([mutation.txt](mutation.txt), [mutation-auto.txt](mutation-auto.txt)), defects D1-D7, U1-U5, system checks S1-S6b |
| 4 Limitations, targets, statistics | [LO4-evaluation.md](LO4-evaluation.md) | Gaps G1-G10 with status, targets, achieved vs target, performance statistics ([../perf/](../perf/), `tools/frame_stats.py`), [playtest-protocol.md](playtest-protocol.md) |
| 5 Review + CI | [LO5-review-ci.md](LO5-review-ci.md) | Checklist C1-C8 and findings R1-R10; [`.github/workflows/ci.yml`](../.github/workflows/ci.yml); fault demos [ci-demo/](ci-demo/); run screenshots [evidence/ci/](evidence/ci/) |

## Reproducing the numbers
| Command | Produces |
|---|---|
| `make test` | 9 unit suites, 90 tests (no window or GPU needed) |
| `make test-san` | The same suites under ASan + UBSan (Linux/CI) |
| `make test-integration` | 13 tests against the real Jolt engine (needs `make libs`) |
| `make coverage` / `make coverage-integration` | gcov for the seams / llvm-cov for `physics.c` |
| `make mutation` / `make mutation-auto` | 47 hand-seeded mutants with a >= 90% gate / 120 systematic ROR mutants |
| `FRAME_LOG=perf/x.csv bin/game` then `python tools/frame_stats.py perf/*.csv` | QA-1 frame-time statistics |

## CI runs (GitHub Actions)
| Run | Commit | Result |
|---|---|---|
| [lo5 #1](https://github.com/Metinis/EdJam2026-tests/actions/runs/45896933917) | `dd69e65` | All three jobs green |
| [demo (a)](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897781033) | `9d5dbdc` | Unit tests red (D3 reintroduced) |
| [demo (b)](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897787964) | `9c7a277` | Only ASan/UBSan red (one-byte allocation error) |
| [demo (c)](https://github.com/Metinis/EdJam2026-tests/actions/runs/45897794968) | `d09dadc` | Only the mutation gate red (85.1%) |
