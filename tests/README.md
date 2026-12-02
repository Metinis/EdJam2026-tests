# Running the tests

Run from the repo root in an MSYS2 UCRT64 shell (Windows) or on Linux.

| Test | Command | Notes |
|---|---|---|
| Run the game | `make run` | builds raylib, flecs and Jolt the first time |
| Unit tests | `make test` | 9 suites, no window or GPU needed |
| Integration (Jolt) | `make libs` once, then `make test-integration` | real physics engine |
| Unit + integration + mutation | `make test-all` | |
| Coverage (unit) | `make coverage-unit` | writes `bin/coverage-unit.txt` |
| Coverage (integration) | `make coverage-integration` | clang + llvm-cov, writes `bin/coverage-integration.txt` |
| Sanitizers | `make test-san` | ASan + UBSan, Linux only |
| Mutation (hand-written) | `make mutation` | fails below 90% |
| Mutation (systematic) | `make mutation-auto` | ~10 min |
| Performance ([QA-1](../docs/LO1-requirements.md#qa-1)) | `FRAME_LOG=perf/run1.csv bin/game`, then `python tools/frame_stats.py perf/*.csv` | play the same route each run |
| Manual system checks | see `docs/LO3-results.md` sec. 4 | debug keys: H, G, F1 |
| Playtest | see `docs/playtest-protocol.md` | |

CI runs the unit tests, sanitizers and mutation check on every push ([`.github/workflows/ci.yml`](../.github/workflows/ci.yml)).
