#pragma once

#include <stdbool.h>

#include "flecs.h"
#include "types.h"

extern ECS_COMPONENT_DECLARE(PistolComp);

typedef struct PistolComp {
    int ammo;
    int magCapacity;
    int magCount;
    f32 cooldown; // seconds until the next shot is allowed
} PistolComp;

PistolComp pistolInit(void);

void pistolSystem(ecs_iter_t* it);
