#pragma once
#include "flecs.h"
#include "types.h"
#include <raylib.h>

extern ECS_COMPONENT_DECLARE(CameraComp);
typedef struct Game Game;

typedef struct CameraComp {
    Camera3D cam;
    Vector3 forward;
    Vector3 right;
    f32 yaw;
    f32 pitch;
} CameraComp;

void moveCamera(ecs_iter_t* it);

CameraComp cameraInit();
