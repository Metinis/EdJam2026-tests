# Playtest Protocol (QR-1 learnability, QR-2 feedback)

> **IDs:** QA-1 frame time (p95 <= 16.7 ms), QA-2 download size, QA-3 portability, QA-4 fire rate, QR-1 easy to learn, QR-2 clear feedback. All IDs (FR, G, D, U, S, R, C): [README.md](README.md#id-key).

A short, repeatable usability session for the qualitative requirements in
[LO1-requirements.md](LO1-requirements.md). It addresses LO4 gap [G9](LO4-evaluation.md#g9). One session takes
about 10 minutes per participant. **Target: 3-5 participants** who have not played the
game.

## Setup
- A native build with sound on: `make run` (Windows: in an MSYS2 UCRT64 shell; Linux/macOS: any shell).
- No debug keys. Do **not** explain the goal or the controls beyond:
  *"WASD to move, mouse to look, left click to shoot, E to interact, R to reload."*
- Have a timer ready, and a notes sheet with the columns below.

## Procedure
1. Ask the participant to **think aloud** ("say what you are looking at and trying to do").
2. Let them play until they win or die, or for 5 minutes at most. Don't help, except to
   repeat the controls sentence.
3. Record:
   - **T1:** the time until they first say or show the goal ("collect cigarettes", or
     picking one up on purpose).
   - Whether they noticed the **cigarette timer bar** before it ran low.
   - Whether they understood **why they died or won** (ask straight after).
   - Moments of confusion (quote them).
4. Ask the questionnaire.

## Questionnaire (1 = strongly disagree ... 5 = strongly agree)
| # | Statement | Requirement |
|---|---|---|
| Q1 | I understood what I had to do without being told. | [QR-1](LO1-requirements.md#qr-1) |
| Q2 | I knew how many cigarettes I still needed. | [QR-1](LO1-requirements.md#qr-1) |
| Q3 | I noticed when I was taking damage. | [QR-2](LO1-requirements.md#qr-2) |
| Q4 | I noticed the timer running low before it was too late. | [QR-2](LO1-requirements.md#qr-2) |
| Q5 | The visual effects (darkened screen edges, messages) told me something was wrong. | [QR-2](LO1-requirements.md#qr-2) |
| Q6 | The controls felt responsive. | [QR-2](LO1-requirements.md#qr-2) / [QA-4](LO1-requirements.md#qa-4) |

Free text: *"What was the most confusing moment?"*

## Pass criteria
- **[QR-1](LO1-requirements.md#qr-1):** median T1 <= 60 s, and median Q1 >= 4.
- **[QR-2](LO1-requirements.md#qr-2):** median Q3, Q4 and Q5 >= 4, and every participant could say why the round ended.

## Results (2 participants)
T1 was not timed with a stopwatch. Both participants started collecting on purpose almost
immediately, because the player spawns facing a cigarette, so T1 was clearly well under
60 s.

| P | T1 (s) | Saw timer? | Knew why round ended? | Q1 | Q2 | Q3 | Q4 | Q5 | Q6 |
|---|---|---|---|---|---|---|---|---|---|
| 1 | not timed (quick) | Yes: noticed it resets on pickup | Yes | 4 | 4 | 4 | 2 | 5 | 4 |
| 2 | not timed (quick) | Yes: noticed it resets on pickup | Yes | 5 | 5 | 3 | 3 | 5 | 4 |
| **Median** | | | 2/2 | **4.5** | **4.5** | **3.5** | **2.5** | **5** | **4** |

### Observations (both participants unless stated)
| Observation | Requirement | Finding |
|---|---|---|
| Understood the goal quickly: they spawn in front of a pickup | [QR-1](LO1-requirements.md#qr-1) | Supports [QR-1](LO1-requirements.md#qr-1) |
| Noticed that the timer resets on pickup | [QR-2](LO1-requirements.md#qr-2) | Supports [QR-2](LO1-requirements.md#qr-2) |
| Noticed the messages saying they need a pickup | [QR-2](LO1-requirements.md#qr-2) | Supports [QR-2](LO1-requirements.md#qr-2) (Q5 = 5) |
| Always clear why they died or won | [QR-2](LO1-requirements.md#qr-2) / [FR-5](LO1-requirements.md#fr-5) | Supports [QR-2](LO1-requirements.md#qr-2) |
| Took a while to notice that a pickup also heals them | [QR-2](LO1-requirements.md#qr-2) | [U1](LO3-results.md#u1) |
| Tapped the pistol instead of realising they could hold to fire | [QR-1](LO1-requirements.md#qr-1) | [U2](LO3-results.md#u2) |
| Discovered bunny-hopping late | [QR-1](LO1-requirements.md#qr-1) | [U3](LO3-results.md#u3) |
| Low timer often noticed too late (Q4 2 and 3) | [QR-2](LO1-requirements.md#qr-2) | [U4](LO3-results.md#u4) |
| Damage noticed only moderately (Q3 4 and 3) | [QR-2](LO1-requirements.md#qr-2) | [U5](LO3-results.md#u5) |
| Frames drop in the open area when many enemies chase the player | [QA-1](LO1-requirements.md#qa-1) | [D6](LO3-results.md#d6) (matches [S6b](LO3-results.md#s6b)) |
| Collision shapes don't match the walls on some edges | - | [D7](LO3-results.md#d7) |

### Verdict
- **[QR-1](LO1-requirements.md#qr-1): partly shown.** Median Q1 is 4.5 (>= 4), but the other half of the pass rule
  (median T1 <= 60 s) can't be checked because T1 was not timed; both players looked quick. Secondary mechanics (hold-to-fire, bunny-hopping, healing) are less discoverable.
  [QR-1](LO1-requirements.md#qr-1) only asks about the goal, but these findings are recorded as [U1](LO3-results.md#u1)-U3.
- **[QR-2](LO1-requirements.md#qr-2): not met.** The messages and darkened screen edges work (Q5 = 5), and both players understood
  why each round ended. But **Q3 (damage) median 3.5 and Q4 (low timer) median 2.5 are
  below 4.** The most useful fix is a stronger low-timer cue, such as a sound or a pulsing
  bar.

**Limitations:**
- This is a small, informal sample of people I could easily ask: **2 players**, below the
  3-5 target, with one person running the sessions, and T1 was not timed.
- A median of two scores is their mean. The results are a rough guide, not
  statistically representative.
- They are still useful because they found five usability issues and confirmed [D6](LO3-results.md#d6)
  independently of the frame logs.
