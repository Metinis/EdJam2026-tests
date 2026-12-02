# Self-evaluation

Scores use the course grading scheme: 2 = tried, 3 = done with evidence, 4 = done
thoroughly with evidence, 5 = beyond the course. Each LO mark is (sum of its 4 scores)
x 5, as a percentage.

## Weights
| LO | Weight | Why |
|---|---|---|
| 1 | 20% | Solid, but standard |
| 2 | 15% | Weakest on test-driven development: the plan changed over time, but only the defect fixes were test-first |
| 3 | 25% | The widest and best-evidenced work: 14 techniques, two sets of mutants, defects found per technique |
| 4 | 20% | Good statistics, an honest QA-1 failure with its cause found, and a missed coverage target closed |
| 5 | 20% | A real, working CI pipeline with a demo, and a review that found the cause of a failure |

## Scores
| # | Score | Why (evidence) |
|---|---|---|
| 1.1 | 4 | 10 functional requirements, plus safety, liveness and robustness rules, 4 measurable and 2 qualitative ones, 4 stakeholders (`LO1-requirements.md` sections 1-3) |
| 1.2 | 3 | Every requirement has a level and a reason. Integration level is the weakest (G1) |
| 1.3 | 4 | Every requirement has a technique and an oracle, and the rejected approaches are explained |
| 1.4 | 4 | Limits named at the start; all 3 expected-fail tests for unclear or suspect rules turned out to be real defects (D1-D3) |
| **LO1** | **15/20 = 75%** | |
| 2.1 | 3 | Risk-ranked V-model plan that changed over time (seams, XFAIL -> regression tests, new tests from mutants). Test-first only for the defect fixes |
| 2.2 | 4 | 6 known gaps listed with their effect on confidence; LO4 later confirmed them |
| 2.3 | 4 | Seams, fake drawing calls, a game world with no window, XFAIL test harness, gcov/llvm-cov, sanitizers, per-frame timing log |
| 2.4 | 3 | The timing log found D4 and located D6, and its limits are listed. The suggested improvement (input replay) wasn't built |
| **LO2** | **14/20 = 70%** | |
| 3.1 | 4 | 14 techniques, planned vs used (`LO3-results.md` section 1), including `malloc` fault injection and clang coverage of engine code |
| 3.2 | 4 | A measure of "enough" for each technique, and a shown case where coverage alone wasn't enough (mutant A1) |
| 3.3 | 4 | 107 tests, coverage, two mutant sets, 8 defects and 5 usability issues, checks S1-S6b, all repeatable with `make` |
| 3.4 | 4 | Defects per technique; the first systematic mutation run (79.2%) showed my hand-picked mutants were biased, and all 25 survivors were sorted |
| **LO3** | **16/20 = 80%** | |
| 4.1 | 4 | 10 gaps (G1-G10), each with its effect and its status after a second round |
| 4.2 | 4 | Targets based on risk, including statistical ones (how precise p95 must be), and a restart soak test |
| 4.3 | 4 | An exact binomial interval for the QA-1 failure rate (2/10 runs). Verdicts that only partly meet a target are marked so (coverage measured for one file, QR-1 without T1, heap not measured). 10 runs overturned a 3-run pass, the spread was traced to the number of enemies, and I explain why a t-interval does not fit those runs |
| 4.4 | 4 | Next steps are in order with time estimates, each tied to the target it would close. Where a step was cheap it was carried out: 3 more tests took `physics.c` from 65.2% to 72.95%, meeting the 70% target for `physics.c`, the only file measured. The D6 fix (likely cause in LO5 R1) and the replay system are still to do |
| **LO4** | **16/20 = 80%** | |
| 5.1 | 4 | Checklist C1-C8 plus static analysis. Found the likely cause of D6 (R1, with an A/B run to confirm it) and fixed a wiring bug (R4). Only one reviewer |
| 5.2 | 4 | A 5-job GitHub Actions pipeline that was built and run: unit tests, sanitizers, mutation gate, native game build + integration tests, web build + size check. The game jobs found D8 on their first run. Reasons given for what stays manual |
| 5.3 | 4 | Tests, sanitizers and a mutation-score check, and the check was shown to fail the build |
| 5.4 | 4 | 4 linked runs: one clean pass, and 3 planted faults each caught only by the job meant for it |
| **LO5** | **16/20 = 80%** | |

## Total
| LO | Mark | Weight | Points |
|---|---|---|---|
| 1 | 75 | 0.20 | 15.0 |
| 2 | 70 | 0.15 | 10.5 |
| 3 | 80 | 0.25 | 20.0 |
| 4 | 80 | 0.20 | 16.0 |
| 5 | 80 | 0.20 | 16.0 |
| **Total** | | 1.00 | **77.5** |
