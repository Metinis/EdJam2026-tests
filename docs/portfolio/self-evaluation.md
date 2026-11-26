# Self-evaluation (draft, for the Microsoft Form)

These scores follow `software-testing-grading-scheme_0.pdf`:
- **2** = activities attempted, but no clear grasp of them (2 everywhere = 40).
- **3** = activities evidenced (60).
- **4** = carried out thoroughly and evidenced; *audited carefully* (80).
- **5** = beyond the course, with significant improvement.

Each LO mark is (sum of its 4 scores) x 5, giving a percentage. Weights are 15-25%, in
steps of 5, and add up to 100.

**These are my draft scores. Adjust them before submitting.** I've marked the 4s an
auditor is most likely to challenge with (!). If you've passed an LO's quiz, no score in
that LO can go below 2.

## Weights
| LO | Weight | Why |
|---|---|---|
| 1 | 20% | Solid, but standard |
| 2 | 15% | Weakest on test-driven development (TDD): the plan evolved, but only the defect fixes were test-first |
| 3 | **25%** | The broadest and best-evidenced work: 14 techniques, two mutation sets, yield per technique |
| 4 | 20% | Strong statistics and an honest QA-1 fail with a cause |
| 5 | 20% | Real CI and a working demo, plus a review that found the cause of a failure |

## Scores
| # | Score | Justification (evidence) |
|---|---|---|
| 1.1 | 4 | 10 FRs plus safety, liveness and robustness rules, 4 measurable and 2 qualitative attributes, 4 stakeholders (`LO1-requirements.md` section 1-3) |
| 1.2 | 3 | Every requirement has a level and a rationale. The integration level is the thinnest (G1) |
| 1.3 | 4 | Each requirement has a technique and an oracle, and the rejected approaches are justified |
| 1.4 (!) | 4 | The limits are named up front, and all 3 expected-fail tests written for unclear rules or suspected bugs turned out to be real defects (D1-D3) |
| **LO1** | **15/20 = 75%** | |
| 2.1 | 3 | Risk-ranked V-model plan that evolved (seams, XFAIL->regression, mutation-driven tests). TDD only for defect fixes |
| 2.2 (!) | 4 | 6 omissions listed with their effect on confidence, and LO4 later confirmed them |
| 2.3 | 4 | Seams, link-time stubs, headless ECS, XFAIL harness, gcov/llvm-cov, sanitizers, per-pass `FRAME_LOG` CSV |
| 2.4 | 3 | The instrumentation found D4 and located D6; its limits are stated. The proposed improvement (replay) wasn't built |
| **LO2** | **14/20 = 70%** | |
| 3.1 | 4 | 14 techniques, planned vs actual (`LO3-results.md` section 1). Candidate for 5? Linker-level `malloc` fault injection and clang source-based coverage of engine code go beyond the course tooling, but the improvement is modest |
| 3.2 | 4 | A criterion per technique, including the demonstration that coverage alone is insufficient (A1) |
| 3.3 | 4 | 103 tests, coverage, two mutation sets, 7 defects and 5 usability issues, S1-S6b, all reproducible from `make` targets |
| 3.4 (!) | 4 | Yield per technique; the first systematic mutation run (79.2%) showed my hand-picked mutants were biased, and all 25 survivors were classified |
| **LO3** | **16/20 = 80%** | |
| 4.1 | 4 | G1-G10, each with its consequence and status after a second round |
| 4.2 | 4 | Risk-based targets, including statistical ones (a confidence-interval width on p95, a 95% bound on restart failure) |
| 4.3 (!) | 4 | Student-t CIs, runs-needed estimate, rule of three. The 10 runs overturned a 3-run pass, and the variance was traced to enemy count |
| 4.4 | 3 | Actions are prioritised with effort estimates, but most aren't done (D6 fix, G1/G2 harness) |
| **LO4** | **15/20 = 75%** | |
| 5.1 (!) | 4 | Targeted checklist C1-C8 and static analysis. Found the cause of D6 (R1) and fixed a wiring bug (R4). Single reviewer |
| 5.2 | 4 | A 3-job GitHub Actions pipeline, built and run (the scheme only asks for a design), with reasons for what is kept out of CI |
| 5.3 | 4 | Tests, sanitizers and a mutation-score gate, with the gate shown to change the exit code |
| 5.4 | 4 | 4 linked runs: a green baseline, and 3 seeded faults each caught only by the intended job |
| **LO5** | **16/20 = 80%** | |

## Total
| LO | Mark | Weight | Contribution |
|---|---|---|---|
| 1 | 75 | 0.20 | 15.0 |
| 2 | 70 | 0.15 | 10.5 |
| 3 | 80 | 0.25 | 20.0 |
| 4 | 75 | 0.20 | 15.0 |
| 5 | 80 | 0.20 | 16.0 |
| **Total** | | 1.00 | **76.5** |

With the default 20% on every LO the total would be 76.0, so the chosen weights add 0.5.

**Risk note:** the grading scheme says 4s are audited carefully. If the (!) items each
drop to 3, the total falls to about 71.5. The portfolio's specific numbers and links are
what support the 4s, so check that the repo is readable by auditors before you submit.
