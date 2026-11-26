# Self-evaluation (draft, for the Microsoft Form)

Scores follow the grading scheme (`software-testing-grading-scheme_0.pdf`):
- **2** = tried, but no clear understanding shown (2 everywhere = 40%).
- **3** = done, with evidence (60%).
- **4** = done thoroughly, with evidence; auditors check these closely (80%).
- **5** = goes beyond the course and gives a clear improvement.

Each LO mark is (sum of its 4 scores) x 5, as a percentage. Each LO weight must be
15-25%, in steps of 5, and all weights must add up to 100.

**These are draft scores. Change them before you submit.** Scores marked (!) are the 4s
an auditor is most likely to question. If you passed an LO's quiz, no score in that LO
can be below 2.

## Weights
| LO | Weight | Why |
|---|---|---|
| 1 | 20% | Solid, but standard |
| 2 | 15% | Weakest on test-driven development: the plan changed over time, but only the defect fixes were test-first |
| 3 | **25%** | The widest and best-evidenced work: 14 techniques, two sets of mutants, defects found per technique |
| 4 | 20% | Good statistics, and an honest QA-1 failure with its cause found |
| 5 | 20% | A real, working CI pipeline with a demo, and a review that found the cause of a failure |

## Scores
| # | Score | Why (evidence) |
|---|---|---|
| 1.1 | 4 | 10 functional requirements, plus safety, liveness and robustness rules, 4 measurable and 2 qualitative ones, 4 stakeholders (`LO1-requirements.md` sections 1-3) |
| 1.2 | 3 | Every requirement has a level and a reason. Integration level is the weakest (G1) |
| 1.3 | 4 | Every requirement has a technique and an oracle, and the rejected approaches are explained |
| 1.4 (!) | 4 | Limits named at the start; all 3 expected-fail tests for unclear or suspect rules turned out to be real defects (D1-D3) |
| **LO1** | **15/20 = 75%** | |
| 2.1 | 3 | Risk-ranked V-model plan that changed over time (seams, XFAIL -> regression tests, new tests from mutants). Test-first only for the defect fixes |
| 2.2 (!) | 4 | 6 known gaps listed with their effect on confidence; LO4 later confirmed them |
| 2.3 | 4 | Seams, fake drawing calls, a game world with no window, XFAIL test harness, gcov/llvm-cov, sanitizers, per-frame timing log |
| 2.4 | 3 | The timing log found D4 and located D6, and its limits are listed. The suggested improvement (input replay) wasn't built |
| **LO2** | **14/20 = 70%** | |
| 3.1 | 4 | 14 techniques, planned vs used (`LO3-results.md` section 1). Maybe a 5: the `malloc` fault injection and clang coverage of engine code go beyond the course tools, but the gain is small |
| 3.2 | 4 | A measure of "enough" for each technique, and a shown case where coverage alone wasn't enough (mutant A1) |
| 3.3 | 4 | 103 tests, coverage, two mutant sets, 7 defects and 5 usability issues, checks S1-S6b, all repeatable with `make` |
| 3.4 (!) | 4 | Defects per technique; the first systematic mutation run (79.2%) showed my hand-picked mutants were biased, and all 25 survivors were sorted |
| **LO3** | **16/20 = 80%** | |
| 4.1 | 4 | 10 gaps (G1-G10), each with its effect and its status after a second round |
| 4.2 | 4 | Targets based on risk, including statistical ones (how precise p95 must be, a 95% limit on restart failures) |
| 4.3 (!) | 4 | Confidence intervals, runs-needed estimate, rule of three. 10 runs overturned a 3-run pass, and the spread was traced to the number of enemies |
| 4.4 | 3 | Next steps are in order with time estimates, but most aren't done yet (D6 fix, replay system) |
| **LO4** | **15/20 = 75%** | |
| 5.1 (!) | 4 | Checklist C1-C8 plus static analysis. Found the cause of D6 (R1) and fixed a wiring bug (R4). Only one reviewer |
| 5.2 | 4 | A 3-job GitHub Actions pipeline that was built and run (the scheme only asks for a design), with reasons for what stays out of CI |
| 5.3 | 4 | Tests, sanitizers and a mutation-score check, and the check was shown to fail the build |
| 5.4 | 4 | 4 linked runs: one clean pass, and 3 planted faults each caught only by the job meant for it |
| **LO5** | **16/20 = 80%** | |

## Total
| LO | Mark | Weight | Points |
|---|---|---|---|
| 1 | 75 | 0.20 | 15.0 |
| 2 | 70 | 0.15 | 10.5 |
| 3 | 80 | 0.25 | 20.0 |
| 4 | 75 | 0.20 | 15.0 |
| 5 | 80 | 0.20 | 16.0 |
| **Total** | | 1.00 | **76.5** |

With 20% on every LO the total would be 76.0, so these weights add 0.5.

**Risk:** auditors check 4s closely. If every (!) score drops to 3, the total falls to
about 71.5. The numbers and links in the portfolio are what back up the 4s, so make sure
auditors can open the repo before you submit.
