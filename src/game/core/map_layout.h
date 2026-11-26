#pragma once

#include "core/entity_tag.h"
#include "core/game.h"
#include "core/map_spawns.h"

void mapLayoutSpawn(Game* game);
void mapLayoutCopyToClipboard(ecs_world_t* world);
void mapLayoutDebugPanel(Game* game);
