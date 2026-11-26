#pragma once

#include "flecs.h"
#include "core/render.h"

// F2 toggles it. While on: vsync off, flecs system timing on, and a report
// goes to the log every couple of seconds. Off by default, ~free when off.

typedef enum ProfSection {
    PROF_PASS_SHADOW    = PASS_SHADOW,
    PROF_PASS_OFFSCREEN = PASS_OFFSCREEN,
    PROF_PASS_WORLD     = PASS_WORLD,
    PROF_PASS_SCREEN_FX = PASS_SCREEN_FX,
    PROF_PASS_VIEWMODEL = PASS_VIEWMODEL,
    PROF_PASS_HUD       = PASS_HUD,
    PROF_PRESENT        = PASS_COUNT,
    PROF_SECTION_COUNT,
} ProfSection;

void profileBegin(ProfSection s);
void profileEnd(ProfSection s);

// call once per frame, after renderFrame
void profileFrame(ecs_world_t* world);
