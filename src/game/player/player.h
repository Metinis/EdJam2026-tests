#pragma once
#include "flecs.h"
#include "types.h"

extern ECS_COMPONENT_DECLARE(PlayerComp);

typedef struct PlayerComp {
    int placeholder;
} PlayerComp;

typedef struct Game Game;

ecs_entity_t makePlayerEntity(Game* game);
