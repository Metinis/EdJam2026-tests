#pragma once
#include "flecs.h"
#include "types.h"
#include <raylib.h>

typedef struct BulletHoleComp {
    Vector3 normal;
    f32 age;
} BulletHoleComp;

extern ECS_COMPONENT_DECLARE(BulletHoleComp);

ecs_entity_t spawnBulletHole(ecs_world_t* world, Vector3 point, Vector3 normal);

void renderBulletHole(ecs_iter_t* it);
