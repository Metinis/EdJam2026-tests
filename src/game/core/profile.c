#include "core/profile.h"

#include <stdio.h>
#include <stdlib.h>

#include "raylib.h"
#include "types.h"

#define PROF_REPORT_EVERY 2.0
#define PROF_MAX_SYSTEMS  64

static const char* SECTION_NAMES[PROF_SECTION_COUNT] = {
    [PROF_PASS_SHADOW]    = "pass shadow (all cascades)",
    [PROF_PASS_OFFSCREEN] = "pass offscreen",
    [PROF_PASS_WORLD]     = "pass world",
    [PROF_PASS_SCREEN_FX] = "pass screen fx",
    [PROF_PASS_VIEWMODEL] = "pass viewmodel",
    [PROF_PASS_HUD]       = "pass hud",
    [PROF_PRESENT]        = "EndDrawing (flush + swap)",
};

// Every DrawPass needs an entry here and in SECTION_NAMES (a missing one prints NULL).
static const char* SECTION_COLS[PROF_SECTION_COUNT] = {
    [PROF_PASS_SHADOW]    = "shadow",
    [PROF_PASS_OFFSCREEN] = "offscreen",
    [PROF_PASS_WORLD]     = "world",
    [PROF_PASS_SCREEN_FX] = "screen_fx",
    [PROF_PASS_VIEWMODEL] = "viewmodel",
    [PROF_PASS_HUD]       = "hud",
    [PROF_PRESENT]        = "present",
};

typedef struct SysRow {
    const char* name;
    f64         ms;
} SysRow;

static struct {
    bool         on;
    ecs_world_t* world;

    f64 start[PROF_SECTION_COUNT];
    f64 total[PROF_SECTION_COUNT];
    f64 frameTotal;
    int frames;
    f64 windowStart;

    ecs_entity_t sys[PROF_MAX_SYSTEMS];
    f64          sysLast[PROF_MAX_SYSTEMS];
    int          sysCount;

    // Frame-time log (QA-1 instrumentation): FRAME_LOG=<path.csv> writes one row
    // per frame, independent of the F2 profiler, so vsync is left as the player
    // has it. Per-section columns hold that frame's pass timings.
    FILE* log;
    bool  logChecked;
    long  logFrame;
    f64   frameSec[PROF_SECTION_COUNT];
} s_prof;

static bool timing(void) {
    return s_prof.on || s_prof.log;
}

static void closeFrameLog(void) {
    if (s_prof.log) {
        fclose(s_prof.log);
        s_prof.log = NULL;
    }
}

static void openFrameLog(void) {
    s_prof.logChecked = true;
#ifndef PLATFORM_WEB
    const char* path = getenv("FRAME_LOG");
    if (!path || !*path) {
        return;
    }
    s_prof.log = fopen(path, "w");
    if (!s_prof.log) {
        TraceLog(LOG_WARNING, "PROFILE: cannot open FRAME_LOG '%s'", path);
        return;
    }
    fprintf(s_prof.log, "frame,time_s,frame_ms,vsync");
    for (int i = 0; i < PROF_SECTION_COUNT; ++i) {
        fprintf(s_prof.log, ",%s_ms", SECTION_COLS[i]);
    }
    fputc('\n', s_prof.log);
    atexit(closeFrameLog);
    TraceLog(LOG_INFO, "PROFILE: logging frame times to %s", path);
#endif
}

static void logFrame(void) {
    fprintf(s_prof.log, "%ld,%.4f,%.4f,%d", s_prof.logFrame++, GetTime(), GetFrameTime() * 1000.0,
            IsWindowState(FLAG_VSYNC_HINT) ? 1 : 0);
    for (int i = 0; i < PROF_SECTION_COUNT; ++i) {
        fprintf(s_prof.log, ",%.4f", s_prof.frameSec[i] * 1000.0);
        s_prof.frameSec[i] = 0.0;
    }
    fputc('\n', s_prof.log);
    if (s_prof.logFrame % 120 == 0) {
        fflush(s_prof.log);
    }
}

void profileBegin(ProfSection s) {
    if (timing()) {
        s_prof.start[s] = GetTime();
    }
}

void profileEnd(ProfSection s) {
    if (timing()) {
        f64 dt = GetTime() - s_prof.start[s];
        s_prof.total[s] += dt;
        s_prof.frameSec[s] += dt;
    }
}

static f64 systemTime(ecs_world_t* world, ecs_entity_t e) {
    const ecs_system_t* sys = ecs_system_get(world, e);
    return sys ? (f64)sys->time_spent : 0.0;
}

static void resetWindow(void) {
    for (int i = 0; i < PROF_SECTION_COUNT; ++i) {
        s_prof.total[i] = 0.0;
    }
    for (int i = 0; i < s_prof.sysCount; ++i) {
        s_prof.sysLast[i] = systemTime(s_prof.world, s_prof.sys[i]);
    }
    s_prof.frameTotal  = 0.0;
    s_prof.frames      = 0;
    s_prof.windowStart = GetTime();
}

static void attach(ecs_world_t* world) {
    s_prof.world    = world;
    s_prof.sysCount = 0;
    ecs_measure_system_time(world, true);

    ecs_query_t* q  = ecs_query(world, { .terms = { { .id = EcsSystem } } });
    ecs_iter_t   it = ecs_query_iter(world, q);
    while (ecs_query_next(&it)) {
        for (int i = 0; i < it.count && s_prof.sysCount < PROF_MAX_SYSTEMS; ++i) {
            s_prof.sys[s_prof.sysCount++] = it.entities[i];
        }
    }
    ecs_query_fini(q);
    resetWindow();
}

static void setEnabled(ecs_world_t* world, bool on) {
    s_prof.on = on;
    if (on) {
        ClearWindowState(FLAG_VSYNC_HINT); // otherwise EndDrawing is mostly waiting on vsync
        attach(world);
        TraceLog(LOG_INFO, "PROFILE: on (vsync off)");
    } else {
        ecs_measure_system_time(world, false);
        SetWindowState(FLAG_VSYNC_HINT);
        TraceLog(LOG_INFO, "PROFILE: off");
    }
}

static int cmpRowDesc(const void* a, const void* b) {
    f64 x = ((const SysRow*)a)->ms;
    f64 y = ((const SysRow*)b)->ms;
    return (x < y) - (x > y);
}

static void report(void) {
    f64 n = (f64)s_prof.frames;
    TraceLog(LOG_INFO, "PROFILE: %d frames, avg %.2f ms (%.0f fps)", s_prof.frames,
             s_prof.frameTotal / n * 1000.0, n / s_prof.frameTotal);

    for (int i = 0; i < PROF_SECTION_COUNT; ++i) {
        TraceLog(LOG_INFO, "PROFILE:   %-28s %6.3f ms", SECTION_NAMES[i], s_prof.total[i] / n * 1000.0);
    }

    SysRow rows[PROF_MAX_SYSTEMS];
    for (int i = 0; i < s_prof.sysCount; ++i) {
        f64 now = systemTime(s_prof.world, s_prof.sys[i]);
        rows[i] = (SysRow){ ecs_get_name(s_prof.world, s_prof.sys[i]), (now - s_prof.sysLast[i]) / n * 1000.0 };
    }
    qsort(rows, (size_t)s_prof.sysCount, sizeof rows[0], cmpRowDesc);
    for (int i = 0; i < s_prof.sysCount; ++i) {
        if (rows[i].ms >= 0.005) {
            TraceLog(LOG_INFO, "PROFILE:   %-28s %6.3f ms", rows[i].name ? rows[i].name : "?", rows[i].ms);
        }
    }
}

void profileFrame(ecs_world_t* world) {
    if (!s_prof.logChecked) {
        openFrameLog();
    }
    if (s_prof.log) {
        logFrame();
    }
    if (IsKeyPressed(KEY_F2)) {
        setEnabled(world, !s_prof.on);
    }
    if (!s_prof.on) {
        return;
    }
    if (world != s_prof.world) { // game restarted, new world
        attach(world);
        return;
    }

    s_prof.frames++;
    s_prof.frameTotal += GetFrameTime();

    if (GetTime() - s_prof.windowStart >= PROF_REPORT_EVERY && s_prof.frames > 0) {
        report();
        resetWindow();
    }
}
