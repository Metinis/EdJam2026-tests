#!/usr/bin/env python3
"""Mutation analysis for the unit-tested code (LO3/LO4).

Each mutant puts one small fault into one source file. The script copies that file to
a temp dir, changes it, builds the unit tests that cover the file against the changed
copy and runs them. The repository itself is never modified.

  KILLED    a test failed, crashed or timed out (the fault was noticed)
  SURVIVED  all tests still passed (the fault was NOT noticed)
  INVALID   the mutant did not compile (left out of the score)

Two mutant sets:
  default   the hand-written MUTANTS table below
  --auto    every relational operator (<, <=, >, >=, ==, !=) in the tested files
            replaced by each of the other five (LO4 gap G8)

Tags in the descriptions: ROR = relational operator changed, SDL = statement deleted,
LCR = logical operator (|| / &&) changed.

Run with `make mutation` or `make mutation-auto` (after `make test`). The report goes
to bin/mutation.txt or bin/mutation-auto.txt. `--min-score N` fails the run if the
score is below N% (used as the CI gate in LO5).
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from collections import defaultdict

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
CC = os.environ.get("CC", "clang")
CFLAGS = ["-std=c23", "-O0", "-w", "-Iinclude/raylib/src", "-Iinclude/flecs/include",
          "-Isrc", "-Isrc/game", "-Itests"]
LIBS = ["-lws2_32", "-ldbghelp"] if os.name == "nt" else ["-lm", "-lpthread"]
FLECS_OBJ = os.path.join("bin", "tests", "flecs.o")
TIMEOUT_S = 20

# test suite -> (test file, sources it links, needs flecs)
TESTS = {
    "arena": ("tests/test_arena.c", ["src/memory/arena.c"], False),
    "health": ("tests/test_health.c",
               ["src/game/character/health.c", "tests/stubs_render.c"], True),
    "withdrawal": ("tests/test_withdrawal.c", ["src/game/player/withdrawal_stage.c"], False),
    "pistol": ("tests/test_pistol.c", ["src/game/weapons/pistol_logic.c"], False),
    "game_outcome": ("tests/test_game_outcome.c", ["src/game/core/outcome.c"], False),
    "collector": ("tests/test_collector.c", ["src/game/player/collector_logic.c"], False),
    "enemy_fsm": ("tests/test_enemy_fsm.c", ["src/game/enemy/enemy_fsm.c"], False),
    "arena_oom": ("tests/test_arena_oom.c", ["src/memory/arena.c"], False),
}
TEST_LDFLAGS = {"arena_oom": ["-Wl,--wrap=malloc"]}  # malloc fault injection

PISTOL = "src/game/weapons/pistol_logic.c"
STAGE = "src/game/player/withdrawal_stage.c"
OUTCOME = "src/game/core/outcome.c"
COLLECT = "src/game/player/collector_logic.c"
FSM = "src/game/enemy/enemy_fsm.c"
HEALTH = "src/game/character/health.c"
ARENA = "src/memory/arena.c"

# A mutant is killed if any suite that covers its file fails.
FILE_TESTS = {
    PISTOL: ["pistol"], STAGE: ["withdrawal"], OUTCOME: ["game_outcome"],
    COLLECT: ["collector"], FSM: ["enemy_fsm"], HEALTH: ["health"],
    ARENA: ["arena", "arena_oom"],
}


def swap(old, new):
    """Replace the (unique) text `old` with `new`."""
    return ("swap", old, new)


def delete(text, lines=1):
    """Delete the line containing the (unique) `text`, plus the next lines-1 lines."""
    return ("delete", text, lines)


# (id, what the fault does, change)
MUTANTS = {
    PISTOL: [
        ("P1", "fire with empty mag (ROR)", swap("p->ammo > 0 &&", "p->ammo >= 0 &&")),
        ("P2", "cooldown boundary (ROR)", swap("p->cooldown <= 0.0f", "p->cooldown < 0.0f")),
        ("P3", "firing does not use a round (SDL)", delete("p->ammo--;")),
        ("P4", "no fire cooldown (SDL)", delete("p->cooldown = PISTOL_FIRE_INTERVAL;")),
        ("P5", "reload without mags (ROR)", swap("p->magCount > 0 &&", "p->magCount >= 0 &&")),
        ("P6", "reload when full (ROR)", swap("p->ammo < p->magCapacity", "p->ammo <= p->magCapacity")),
        ("P7", "auto/manual reload (LCR)", swap("(in.reload || p->ammo <= 0)", "(in.reload && p->ammo <= 0)")),
        ("P8", "reload ignores busy anim (cond. removal)", swap(" && !in.animBusy", "")),
        ("P9", "reload consumes no mag (SDL)", delete("p->magCount--;")),
        ("P10", "cooldown not clamped at 0", swap("fmaxf(p->cooldown - dt, 0.0f)", "(p->cooldown - dt)")),
        ("P11", "fire ignores animation (cond. removal)", swap(" && in.animCanFire", "")),
    ],
    STAGE: [
        ("W1", "calm/craving boundary (ROR)", swap("> CRAVING_BELOW", ">= CRAVING_BELOW")),
        ("W2", "craving/tweaking boundary (ROR)", swap("> TWEAKING_BELOW", ">= TWEAKING_BELOW")),
        ("W3", "tweaking/halluc. boundary (ROR)", swap("> HALLUCINATING_BELOW", ">= HALLUCINATING_BELOW")),
        ("W4", "wrong stage returned", swap("return STAGE_CRAVING;", "return STAGE_TWEAKING;")),
    ],
    OUTCOME: [
        ("O1", "death at exactly 0 HP (ROR)", swap("health->health <= 0.0f", "health->health < 0.0f")),
        ("O2", "win needs 14 (ROR)", swap(">= CIGARETTES_TO_WIN", "> CIGARETTES_TO_WIN")),
        ("O3", "missing NULL check", swap("if (health && ", "if (")),
        ("O4", "death not reported", swap("return OUTCOME_DEATH;", "return OUTCOME_NONE;")),
        # Re-introduce the D3 defect fixed in LO4: its regression tests must catch it.
        ("R3", "re-introduce D3 (no latch)",
         swap("prev != OUTCOME_NONE ? prev : gameOutcome(health, collector)", "gameOutcome(health, collector)")),
        ("R4", "latch only wins (partial D3)",
         swap("prev != OUTCOME_NONE ? prev :", "prev == OUTCOME_WIN ? prev :")),
    ],
    COLLECT: [
        ("C1", "timer runs while inactive", swap("if (!timerActive) {", "if (false) {")),
        ("C2", "expiry boundary (ROR)", swap("c->timer <= 0.0f", "c->timer < 0.0f")),
        ("C3", "timer not clamped (SDL)", delete("c->timer = 0.0f;")),
        ("C4", "pickup not counted (SDL)", delete("c->cigarettes++;")),
        ("C5", "timer not refilled (SDL)", delete("c->timer = CIGARETTE_TIME_LIMIT;")),
    ],
    FSM: [
        ("E1", "skip scream", swap("in.canSee ? ENEMY_HURT", "in.canSee ? ENEMY_CHASE")),
        ("E2", "attack range boundary (ROR)", swap("in.dist < ENEMY_ATTACK_RANGE", "in.dist <= ENEMY_ATTACK_RANGE")),
        ("E3", "attack height boundary (ROR)", swap("in.dy < ENEMY_ATTACK_HEIGHT", "in.dy <= ENEMY_ATTACK_HEIGHT")),
        ("E4", "lose-sight boundary (ROR)",
         swap("lostSightTimer > ENEMY_LOSE_SIGHT_TIME", "lostSightTimer >= ENEMY_LOSE_SIGHT_TIME")),
        ("E5", "wrong state after clip", swap("in.animDone ? ENEMY_CHASE : s", "in.animDone ? ENEMY_IDLE : s")),
        ("E6", "shot always forces chase", swap("s == ENEMY_IDLE ? ENEMY_CHASE : s", "ENEMY_CHASE")),
        ("E7", "hit reach not extended",
         swap("ENEMY_ATTACK_RANGE * ENEMY_ATTACK_REACH", "ENEMY_ATTACK_RANGE")),
        ("E8", "never gives up chase (SDL)", delete("lostSightTimer > ENEMY_LOSE_SIGHT_TIME", lines=3)),
    ],
    HEALTH: [
        ("H1", "damage not clamped at 0", swap("fmaxf(hc->health - damage, 0.0f)", "(hc->health - damage)")),
        ("H2", "heal-when-dead boundary (ROR)", swap("hc->health <= 0.0f) {", "hc->health < 0.0f) {")),
        ("H3", "heal not capped", swap("fminf(hc->health + amount, hc->maxHealth)", "(hc->health + amount)")),
        ("H4", "no hurt flash (SDL)", delete("hc->hurtTimer = hc->hurtTime;")),
        ("H5", "hurt timer goes negative",
         swap("fmaxf(health[i].hurtTimer - it->delta_time, 0.0f)", "(health[i].hurtTimer - it->delta_time)")),
        # Re-introduce the D2 defect fixed in LO4.
        ("R2", "re-introduce D2 (negative damage)", swap("if (!hc || !(damage > 0.0f)) {", "if (!hc) {")),
    ],
    ARENA: [
        ("A1", "exact fit opens new region (ROR)",
         swap("arena->end->length < size_bytes", "arena->end->length <= size_bytes")),
        ("A2", "allocations overlap (SDL)", delete("arena->end->length += size_bytes;")),
        ("A3", "new region not linked (SDL)", delete("prev->next = arena->end;")),
        # region_create(MAX(...)) appears twice; the "arena->end = prev" line picks the
        # second one, in the region-chaining path.
        ("A4", "oversized alloc gets a 4 KB region",
         swap("MAX(INIT_REGION_CAPACITY, size_bytes));\n        if (!arena->end) {\n            arena->end = prev;",
              "INIT_REGION_CAPACITY);\n        if (!arena->end) {\n            arena->end = prev;")),
        ("A5", "free leaves dangling pointers (SDL)", delete("arena->begin = NULL;", lines=2)),
        ("A6", "malloc failure unchecked (SDL)", delete("if (!region) {", lines=3)),
        # Re-introduce the D1 defect fixed in LO4.
        ("R1", "re-introduce D1 (no alignment)", delete("size_bytes = (size_bytes + ARENA_ALIGN - 1)")),
    ],
}
# Report order (kept from the first version of the table, so old reports diff cleanly).
ORDER = ("P1 P2 P3 P4 P5 P6 P7 P8 P9 P10 P11 W1 W2 W3 W4 O1 O2 O3 O4 C1 C2 C3 C4 C5 "
         "E1 E2 E3 E4 E5 E6 E7 E8 H1 H2 H3 H4 H5 A1 A2 A3 A4 A5 A6 R1 R2 R3 R4").split()


def apply_change(src, change):
    """Return the mutated source, or None if the target text is not unique."""
    kind, text, arg = change
    if src.count(text) != 1:
        return None
    if kind == "swap":
        return src.replace(text, arg)
    lines = src.splitlines(keepends=True)
    i = next(n for n, line in enumerate(lines) if text in line)
    return "".join(lines[:i] + lines[i + arg:])


def run(cmd, timeout=None):
    return subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)


def build_and_run(test, override_src=None, override_path=None, workdir=None):
    test_file, srcs, flecs = TESTS[test]
    srcs = [override_path if s == override_src else s for s in srcs]
    # the mutated copy lives in a temp dir, so add its original folder for "arena.h" etc.
    extra = ["-I" + os.path.dirname(override_src)] if override_src else []
    exe = os.path.join(workdir, f"test_{test}.exe")
    cmd = ([CC] + CFLAGS + extra + [test_file] + srcs + ([FLECS_OBJ] if flecs else [])
           + LIBS + TEST_LDFLAGS.get(test, []) + ["-o", exe])
    if run(cmd).returncode != 0:
        return "INVALID"
    try:
        result = run([exe], timeout=TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return "KILLED"  # e.g. a loop that never ends
    return "KILLED" if result.returncode != 0 else "SURVIVED"


def kill_status(path, mutated_src, mid, work):
    """Build and run every suite that covers `path` against the mutated source."""
    mdir = os.path.join(work, mid)
    os.makedirs(mdir)
    mpath = os.path.join(mdir, os.path.basename(path))
    with open(mpath, "w", newline="") as f:
        f.write(mutated_src)
    statuses = [build_and_run(t, override_src=path, override_path=mpath, workdir=mdir)
                for t in FILE_TESTS[path]]
    if "KILLED" in statuses:
        return "KILLED"
    return "INVALID" if "INVALID" in statuses else "SURVIVED"


def read_source(path):
    with open(os.path.join(ROOT, path), newline="") as f:
        return f.read()


def hand_mutants():
    """Yield (id, path, description, mutated source or None) for the MUTANTS table."""
    rows = {mid: (path, desc, change)
            for path, entries in MUTANTS.items() for mid, desc, change in entries}
    for mid in ORDER:
        path, desc, change = rows[mid]
        src = read_source(path)
        eol = "\r\n" if "\r\n" in src else "\n"
        kind, text, arg = change
        if kind == "swap":
            change = (kind, text.replace("\n", eol), arg.replace("\n", eol))
        yield mid, path, desc, apply_change(src, change)


REL_OPS = ["<", "<=", ">", ">=", "==", "!="]
# a relational operator that is not part of <<, >>, ->, <=> etc.
REL_RE = re.compile(r"(?<![<>=!\-])(<=|>=|==|!=|<|>)(?![<>=])")


def auto_mutants():
    """Yield (id, path, description, mutated source) for every relational-operator mutant."""
    for path in FILE_TESTS:
        lines = read_source(path).split("\n")
        for ln, line in enumerate(lines, 1):
            code = line.split("//")[0]
            if code.lstrip().startswith("#"):
                continue  # includes and macros
            for m in REL_RE.finditer(code):
                for alt in REL_OPS:
                    if alt == m.group(1):
                        continue
                    new_line = line[:m.start()] + alt + line[m.end():]
                    mutated = "\n".join(lines[:ln - 1] + [new_line] + lines[ln:])
                    desc = f"L{ln}: {m.group(1)} -> {alt}   | {line.strip()[:60]}"
                    yield (f"{os.path.basename(path)}:{ln}:{m.start()}:{alt}", path, desc, mutated)


def run_all(mutants, auto, work):
    """Check the unmutated suites pass, then run every mutant. Returns result rows."""
    # If a suite already fails, every mutant would look "killed".
    for t in sorted({t for ts in FILE_TESTS.values() for t in ts}):
        if build_and_run(t, workdir=work) != "SURVIVED":
            sys.exit(f"baseline test '{t}' does not pass; fix it before mutation testing")

    results = []
    for n, (mid, path, desc, mutated) in enumerate(mutants):
        if mutated is None:
            status = "INVALID (pattern not unique)"
        else:
            status = kill_status(path, mutated, f"m{n}", work)
        results.append((mid, path, desc, status))
        if not auto or status != "KILLED":
            print(f"{mid:4} {status:9} {path}: {desc}", flush=True)
    return results


def write_report(results, auto):
    """Write bin/mutation(-auto).txt and return the overall score in percent."""
    killed_valid = defaultdict(lambda: [0, 0])  # path -> [killed, valid]
    for _, path, _, status in results:
        if not status.startswith("INVALID"):
            killed_valid[path][1] += 1
            killed_valid[path][0] += status == "KILLED"

    summary = ["", f"{'file':40} killed/valid  score"]
    total_killed = total_valid = 0
    for path, (killed, valid) in killed_valid.items():
        total_killed += killed
        total_valid += valid
        summary.append(f"{path:40} {killed:3}/{valid:<3}       {100.0 * killed / valid:5.1f}%")
    score = 100.0 * total_killed / total_valid
    summary.append(f"{'TOTAL':40} {total_killed:3}/{total_valid:<3}       {score:5.1f}%")

    title = "Systematic ROR mutation (--auto)" if auto else "Hand-seeded mutation analysis"
    lines = [f"{title} (tests/mutation/run_mutants.py)", ""]
    lines += [f"{mid:4} {status:9} {path}: {desc}" for mid, path, desc, status in results]
    lines += summary
    print("\n" + "\n".join(summary[1:]))

    os.makedirs(os.path.join(ROOT, "bin"), exist_ok=True)
    out = "mutation-auto.txt" if auto else "mutation.txt"
    with open(os.path.join(ROOT, "bin", out), "w") as f:
        f.write("\n".join(lines) + "\n")
    return score


def main():
    auto = "--auto" in sys.argv
    min_score = None
    if "--min-score" in sys.argv:
        min_score = float(sys.argv[sys.argv.index("--min-score") + 1])
    if not os.path.exists(os.path.join(ROOT, FLECS_OBJ)):
        sys.exit("bin/tests/flecs.o missing: run `make test` first")

    work = tempfile.mkdtemp(prefix="mutants-")
    try:
        results = run_all(auto_mutants() if auto else hand_mutants(), auto, work)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    score = write_report(results, auto)

    # CI gate (LO5). The raw score counts equivalent mutants as survivors, so it is a
    # lower bound on the "excluding equivalent" score that the LO4 target uses.
    if min_score is not None and score < min_score:
        sys.exit(f"mutation score {score:.1f}% is below the gate of {min_score:.1f}%")


if __name__ == "__main__":
    main()
