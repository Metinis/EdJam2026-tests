#pragma once
#include "flecs.h"
#include "types.h"
#include "character/character.h"

extern ECS_COMPONENT_DECLARE(ControllerComp);

typedef struct ControllerComp {
    f32 speed;
    f32 jumpSpeed;
    f32 accel;
    f32 decel;
    f32 airControl;
    f32 airAccel;
    f32 airSpeedCap;
    CharacterShape shape;
    bool grounded;
    bool noclip;
} ControllerComp;

void controllerSystem(ecs_iter_t* it);
