# Playtest Protocol (QR-1 learnability, QR-2 feedback)

A short, repeatable usability session for the qualitative requirements in
[LO1-requirements.md](LO1-requirements.md). It addresses LO4 gap G9. One session takes
about 10 minutes per participant. **Target: 3-5 participants** who have not played the
game.

## Setup
- A native build (`make MSYSTEM=UCRT64 && bin/game`), with sound on.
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
| Q1 | I understood what I had to do without being told. | QR-1 |
| Q2 | I knew how many cigarettes I still needed. | QR-1 |
| Q3 | I noticed when I was taking damage. | QR-2 |
| Q4 | I noticed the timer running low before it was too late. | QR-2 |
| Q5 | The visual effects (vignette, messages) told me something was wrong. | QR-2 |
| Q6 | The controls felt responsive. | QR-2 / QA-4 |

Free text: *"What was the most confusing moment?"*

## Pass criteria
- **QR-1:** median T1 <= 60 s, and median Q1 >= 4.
- **QR-2:** median Q3, Q4 and Q5 >= 4, and every participant could say why the round ended.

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
| Understood the goal quickly: they spawn in front of a pickup | QR-1 | Supports QR-1 |
| Noticed that the timer resets on pickup | QR-2 | Supports QR-2 |
| Noticed the messages saying they need a pickup | QR-2 | Supports QR-2 (Q5 = 5) |
| Always clear why they died or won | QR-2 / FR-5 | Supports QR-2 |
| Took a while to notice that a pickup also heals them | QR-2 | U1 |
| Tapped the pistol instead of realising they could hold to fire | QR-1 | U2 |
| Discovered bunny-hopping late | QR-1 | U3 |
| Low timer often noticed too late (Q4 2 and 3) | QR-2 | U4 |
| Damage noticed only moderately (Q3 4 and 3) | QR-2 | U5 |
| Frames drop in the open area when many enemies are aggroed | QA-1 | D6 (matches S6b) |
| Mesh colliders imperfect on some edges | - | D7 |

### Verdict
- **QR-1: met (small sample).** Median Q1 is 4.5 (>= 4). T1 was observed as quick but not
  timed. Secondary mechanics (hold-to-fire, bunny-hopping, healing) are less discoverable.
  QR-1 only asks about the goal, but these findings are recorded as U1-U3.
- **QR-2: not met.** The messages and vignette work (Q5 = 5), and both players understood
  why each round ended. But **Q3 (damage) median 3.5 and Q4 (low timer) median 2.5 are
  below 4.** The most useful fix is a stronger low-timer cue, such as a sound or a pulsing
  bar.

**Limitations:**
- This is a small, informal convenience sample: **n = 2**, below the 3-5 target, with one
  facilitator, and T1 was not timed.
- A median of two scores is their mean. The results are a rough guide, not
  statistically representative.
- They are still useful because they found five usability issues and confirmed D6
  independently of the frame logs.
