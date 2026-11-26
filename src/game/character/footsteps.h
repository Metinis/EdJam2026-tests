#pragma once

#include <stdbool.h>

#include "flecs.h"
#include "raylib.h"
#include "types.h"

#define FOOTSTEP_COUNT 4

extern ECS_COMPONENT_DECLARE(Footsteps);

typedef struct Footsteps {
    Sound samples[FOOTSTEP_COUNT];
    int last;
    f32 timer;
    bool wasGrounded;
} Footsteps;

Footsteps footstepsLoad(const char* pathFmt);
void footstepsUnload(Footsteps* fs);
void footstepsUpdate(Footsteps* fs, bool grounded, f32 horizontalSpeed, f32 dt);

void footstepsSystem(ecs_iter_t* it);
