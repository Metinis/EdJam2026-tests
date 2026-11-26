#pragma once

#include "core/entity_tag.h"
#include "core/game.h"

typedef struct MapSpawn {
    EntityKind kind;
    Vector3 pos;
} MapSpawn;

void mapLayoutSpawn(Game* game);
void mapLayoutCopyToClipboard(ecs_world_t* world);
void mapLayoutDebugPanel(Game* game);
