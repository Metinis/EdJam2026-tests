#include "core/profile.h"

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
    [PROF_PASS_HUD]       = "pass hud",
    [PROF_PRESENT]        = "EndDrawing (flush + swap)",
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
} s_prof;

void profileBegin(ProfSection s) {
    if (s_prof.on) {
        s_prof.start[s] = GetTime();
    }
}

void profileEnd(ProfSection s) {
    if (s_prof.on) {
        s_prof.total[s] += GetTime() - s_prof.start[s];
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
