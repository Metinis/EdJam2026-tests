#!/usr/bin/env python3
"""Mutation analysis for the unit-tested code (LO3/LO4 adequacy).

Two mutant sets:
  default   the hand-seeded MUTANTS table below (typical faults per rule)
  --auto    systematic relational-operator replacement (ROR): every <, <=, >, >=,
            ==, != in the unit-tested files is replaced by each of the other five
            (LO4 gap G8: removes the "hand-picked operators" bias)

Each mutant is one small fault (relational flip, deleted statement, wrong
constant, ...) in one source file. For every mutant the script copies that file
to a temp dir, applies the change, compiles the matching unit test against the
mutated copy and runs it. The repository itself is never modified.

  KILLED    the test binary failed, crashed or timed out (fault detected)
  SURVIVED  all tests still passed (fault NOT detected)
  INVALID   the mutant did not compile (excluded from the score)

Run via `make mutation` / `make mutation-auto` (needs `make test` first for
bin/tests/flecs.o). Writes bin/mutation.txt or bin/mutation-auto.txt.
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

# test name -> (test file, sources it links, needs flecs)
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
# extra link flags per test (fault injection)
TEST_LDFLAGS = {"arena_oom": ["-Wl,--wrap=malloc"]}

PISTOL = "src/game/weapons/pistol_logic.c"
STAGE = "src/game/player/withdrawal_stage.c"
OUTCOME = "src/game/core/outcome.c"
COLLECT = "src/game/player/collector_logic.c"
FSM = "src/game/enemy/enemy_fsm.c"
HEALTH = "src/game/character/health.c"
ARENA = "src/memory/arena.c"

# every suite that exercises a file runs against its mutants (killed if any fails)
FILE_TESTS = {
    PISTOL: ["pistol"], STAGE: ["withdrawal"], OUTCOME: ["game_outcome"],
    COLLECT: ["collector"], FSM: ["enemy_fsm"], HEALTH: ["health"],
    ARENA: ["arena", "arena_oom"],
}

# (id, file, test, original text, mutated text, description)
MUTANTS = [
    ("P1", PISTOL, "pistol", "p->ammo > 0 && p->cooldown", "p->ammo >= 0 && p->cooldown", "fire with empty mag (ROR)"),
    ("P2", PISTOL, "pistol", "p->cooldown <= 0.0f", "p->cooldown < 0.0f", "cooldown boundary (ROR)"),
    ("P3", PISTOL, "pistol", "        p->ammo--;\n", "", "firing does not use a round (SDL)"),
    ("P4", PISTOL, "pistol", "        p->cooldown = PISTOL_FIRE_INTERVAL;\n", "", "no fire cooldown (SDL)"),
    ("P5", PISTOL, "pistol", "p->magCount > 0 &&", "p->magCount >= 0 &&", "reload without mags (ROR)"),
    ("P6", PISTOL, "pistol", "p->ammo < p->magCapacity", "p->ammo <= p->magCapacity", "reload when full (ROR)"),
    ("P7", PISTOL, "pistol", "(in.reload || p->ammo <= 0)", "(in.reload && p->ammo <= 0)", "auto/manual reload (LCR)"),
    ("P8", PISTOL, "pistol", " && !in.animBusy", "", "reload ignores busy anim (cond. removal)"),
    ("P9", PISTOL, "pistol", "        p->magCount--;\n", "", "reload consumes no mag (SDL)"),
    ("P10", PISTOL, "pistol", "fmaxf(p->cooldown - dt, 0.0f)", "(p->cooldown - dt)", "cooldown not clamped at 0"),
    ("P11", PISTOL, "pistol", " && in.animCanFire", "", "fire ignores animation (cond. removal)"),
    ("W1", STAGE, "withdrawal", "timerFrac > CRAVING_BELOW", "timerFrac >= CRAVING_BELOW", "calm/craving boundary (ROR)"),
    ("W2", STAGE, "withdrawal", "timerFrac > TWEAKING_BELOW", "timerFrac >= TWEAKING_BELOW", "craving/tweaking boundary (ROR)"),
    ("W3", STAGE, "withdrawal", "timerFrac > HALLUCINATING_BELOW", "timerFrac >= HALLUCINATING_BELOW", "tweaking/halluc. boundary (ROR)"),
    ("W4", STAGE, "withdrawal", "return STAGE_CRAVING;", "return STAGE_TWEAKING;", "wrong stage returned"),
    ("O1", OUTCOME, "game_outcome", "health->health <= 0.0f", "health->health < 0.0f", "death at exactly 0 HP (ROR)"),
    ("O2", OUTCOME, "game_outcome", ">= CIGARETTES_TO_WIN", "> CIGARETTES_TO_WIN", "win needs 14 (ROR)"),
    ("O3", OUTCOME, "game_outcome", "if (health && ", "if (", "missing NULL check"),
    ("O4", OUTCOME, "game_outcome", "return OUTCOME_DEATH;", "return OUTCOME_NONE;", "death not reported"),
    ("C1", COLLECT, "collector", "if (!timerActive) {", "if (false) {", "timer runs while inactive"),
    ("C2", COLLECT, "collector", "c->timer <= 0.0f", "c->timer < 0.0f", "expiry boundary (ROR)"),
    ("C3", COLLECT, "collector", "        c->timer = 0.0f;\n", "", "timer not clamped (SDL)"),
    ("C4", COLLECT, "collector", "    c->cigarettes++;\n", "", "pickup not counted (SDL)"),
    ("C5", COLLECT, "collector", "    c->timer = CIGARETTE_TIME_LIMIT;\n", "", "timer not refilled (SDL)"),
    ("E1", FSM, "enemy_fsm", "in.canSee ? ENEMY_HURT", "in.canSee ? ENEMY_CHASE", "skip scream"),
    ("E2", FSM, "enemy_fsm", "in.dist < ENEMY_ATTACK_RANGE", "in.dist <= ENEMY_ATTACK_RANGE", "attack range boundary (ROR)"),
    ("E3", FSM, "enemy_fsm", "in.dy < ENEMY_ATTACK_HEIGHT", "in.dy <= ENEMY_ATTACK_HEIGHT", "attack height boundary (ROR)"),
    ("E4", FSM, "enemy_fsm", "in.lostSightTimer > ENEMY_LOSE_SIGHT_TIME", "in.lostSightTimer >= ENEMY_LOSE_SIGHT_TIME", "lose-sight boundary (ROR)"),
    ("E5", FSM, "enemy_fsm", "in.animDone ? ENEMY_CHASE : s", "in.animDone ? ENEMY_IDLE : s", "wrong state after clip"),
    ("E6", FSM, "enemy_fsm", "s == ENEMY_IDLE ? ENEMY_CHASE : s", "ENEMY_CHASE", "shot always forces chase"),
    ("E7", FSM, "enemy_fsm", "ENEMY_ATTACK_RANGE * ENEMY_ATTACK_REACH", "ENEMY_ATTACK_RANGE", "hit reach not extended"),
    ("E8", FSM, "enemy_fsm", "        if (in.lostSightTimer > ENEMY_LOSE_SIGHT_TIME) {\n            return ENEMY_IDLE;\n        }\n", "", "never gives up chase (SDL)"),
    ("H1", HEALTH, "health", "fmaxf(hc->health - damage, 0.0f)", "(hc->health - damage)", "damage not clamped at 0"),
    ("H2", HEALTH, "health", "hc->health <= 0.0f) {", "hc->health < 0.0f) {", "heal-when-dead boundary (ROR)"),
    ("H3", HEALTH, "health", "fminf(hc->health + amount, hc->maxHealth)", "(hc->health + amount)", "heal not capped"),
    ("H4", HEALTH, "health", "    hc->hurtTimer = hc->hurtTime;\n", "", "no hurt flash (SDL)"),
    ("H5", HEALTH, "health", "fmaxf(health[i].hurtTimer - it->delta_time, 0.0f)", "(health[i].hurtTimer - it->delta_time)", "hurt timer goes negative"),
    ("A1", ARENA, "arena", "arena->end->capacity - arena->end->length < size_bytes", "arena->end->capacity - arena->end->length <= size_bytes", "exact fit opens new region (ROR)"),
    ("A2", ARENA, "arena", "    arena->end->length += size_bytes;\n", "", "allocations overlap (SDL)"),
    ("A3", ARENA, "arena", "            prev->next = arena->end;\n", "", "new region not linked (SDL)"),
    ("A4", ARENA, "arena", "        arena->end = region_create(MAX(INIT_REGION_CAPACITY, size_bytes));\n        if (!arena->end) {\n            arena->end = prev;", "        arena->end = region_create(INIT_REGION_CAPACITY);\n        if (!arena->end) {\n            arena->end = prev;", "oversized alloc gets a 4 KB region"),
    ("A5", ARENA, "arena", "    arena->begin = NULL;\n    arena->end = NULL;\n}", "}", "free leaves dangling pointers (SDL)"),
    ("A6", ARENA, "arena", "    if (!region) {\n        return NULL;\n    }\n", "", "malloc failure unchecked (SDL)"),
    # Regression mutants: each re-introduces a defect fixed in LO4, to show its
    # new regression test would catch the defect coming back.
    ("R1", ARENA, "arena", "    size_bytes = (size_bytes + ARENA_ALIGN - 1) & ~(usize)(ARENA_ALIGN - 1);\n", "", "re-introduce D1 (no alignment)"),
    ("R2", HEALTH, "health", "if (!hc || !(damage > 0.0f)) {", "if (!hc) {", "re-introduce D2 (negative damage)"),
    ("R3", OUTCOME, "game_outcome", "prev != OUTCOME_NONE ? prev : gameOutcome(health, collector)", "gameOutcome(health, collector)", "re-introduce D3 (no latch)"),
    ("R4", OUTCOME, "game_outcome", "prev != OUTCOME_NONE ? prev :", "prev == OUTCOME_WIN ? prev :", "latch only wins (partial D3)"),
]


def run(cmd, timeout=None):
    return subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)


def build_and_run(test, override_src=None, override_path=None, workdir=None):
    test_file, srcs, flecs = TESTS[test]
    srcs = [override_path if s == override_src else s for s in srcs]
    # the mutated copy lives in a temp dir: keep its own directory's quoted
    # includes (e.g. arena.c -> "arena.h") resolvable
    extra = ["-I" + os.path.dirname(override_src)] if override_src else []
    exe = os.path.join(workdir, f"test_{test}.exe")
    cmd = ([CC] + CFLAGS + extra + [test_file] + srcs + ([FLECS_OBJ] if flecs else [])
           + LIBS + TEST_LDFLAGS.get(test, []) + ["-o", exe])
    if run(cmd).returncode != 0:
        return "INVALID"
    try:
        r = run([exe], timeout=TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return "KILLED"  # e.g. a loop that never terminates
    return "KILLED" if r.returncode != 0 else "SURVIVED"


def kill_status(path, mutated_src, mid, work):
    """Compile every suite that covers `path` against the mutated source."""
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


REL_OPS = ["<", "<=", ">", ">=", "==", "!="]
# a relational operator that is not part of <<, >>, ->, <=> etc.
REL_RE = re.compile(r"(?<![<>=!\-])(<=|>=|==|!=|<|>)(?![<>=])")


def auto_mutants():
    """Yield (id, path, description, mutated_source) for every ROR mutant."""
    for path in FILE_TESTS:
        src = open(os.path.join(ROOT, path), newline="").read()
        lines = src.split("\n")
        for ln, line in enumerate(lines, 1):
            code = line.split("//")[0]
            if code.lstrip().startswith("#"):
                continue  # includes / macros
            for m in REL_RE.finditer(code):
                for alt in REL_OPS:
                    if alt == m.group(1):
                        continue
                    new_line = line[:m.start()] + alt + line[m.end():]
                    mutated = "\n".join(lines[:ln - 1] + [new_line] + lines[ln:])
                    desc = f"L{ln}: {m.group(1)} -> {alt}   | {line.strip()[:60]}"
                    yield (f"{os.path.basename(path)}:{ln}:{m.start()}:{alt}", path, desc, mutated)


def hand_mutants():
    for mid, path, _test, old, new, desc in MUTANTS:
        src = open(os.path.join(ROOT, path), newline="").read()
        eol = "\r\n" if "\r\n" in src else "\n"
        o, n = old.replace("\n", eol), new.replace("\n", eol)
        if src.count(o) != 1:
            yield mid, path, desc, None
        else:
            yield mid, path, desc, src.replace(o, n)


def main():
    auto = "--auto" in sys.argv
    min_score = None
    if "--min-score" in sys.argv:
        min_score = float(sys.argv[sys.argv.index("--min-score") + 1])
    if not os.path.exists(os.path.join(ROOT, FLECS_OBJ)):
        sys.exit("bin/tests/flecs.o missing: run `make test` first")
    work = tempfile.mkdtemp(prefix="mutants-")
    results = []
    try:
        # Baseline: the unmutated suites must pass, or every mutant looks "killed".
        for t in sorted({t for ts in FILE_TESTS.values() for t in ts}):
            if build_and_run(t, workdir=work) != "SURVIVED":
                sys.exit(f"baseline test '{t}' does not pass; fix it before mutation testing")

        for n, (mid, path, desc, mutated) in enumerate(auto_mutants() if auto else hand_mutants()):
            if mutated is None:
                status = "INVALID (pattern not unique)"
            else:
                status = kill_status(path, mutated, f"m{n}", work)
            results.append((mid, path, desc, status))
            if not auto or status != "KILLED":
                print(f"{mid:4} {status:9} {path}: {desc}", flush=True)
    finally:
        shutil.rmtree(work, ignore_errors=True)

    per_file = defaultdict(lambda: [0, 0])
    title = "Systematic ROR mutation (--auto)" if auto else "Hand-seeded mutation analysis"
    lines = [f"{title} (tests/mutation/run_mutants.py)", ""]
    lines += [f"{mid:4} {status:9} {path}: {desc}" for mid, path, desc, status in results]
    lines += ["", f"{'file':40} killed/valid  score"]
    for _, path, _, status in results:
        if status.startswith("INVALID"):
            continue
        per_file[path][1] += 1
        per_file[path][0] += status == "KILLED"
    tk = tv = 0
    for path, (k, v) in per_file.items():
        tk, tv = tk + k, tv + v
        lines.append(f"{path:40} {k:3}/{v:<3}       {100.0 * k / v:5.1f}%")
    lines.append(f"{'TOTAL':40} {tk:3}/{tv:<3}       {100.0 * tk / tv:5.1f}%")
    report = "\n".join(lines) + "\n"
    print("\n" + "\n".join(lines[len(results) + 2:]))
    os.makedirs(os.path.join(ROOT, "bin"), exist_ok=True)
    out = "mutation-auto.txt" if auto else "mutation.txt"
    with open(os.path.join(ROOT, "bin", out), "w") as f:
        f.write(report)

    # CI gate (LO5): fail when the raw score drops below --min-score. The raw score
    # counts equivalent mutants as survivors, so it is a conservative lower bound
    # on the "excluding equivalent" score that the LO4 target is defined on.
    if min_score is not None and 100.0 * tk / tv < min_score:
        sys.exit(f"mutation score {100.0 * tk / tv:.1f}% is below the gate of {min_score:.1f}%")


if __name__ == "__main__":
    main()
