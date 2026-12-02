#pragma once

#include <stddef.h>

#include "raylib.h"
#include "core/entity_tag.h"

typedef struct MapSpawn {
    EntityKind kind;
    Vector3 pos;
} MapSpawn;

// The level's static spawn table (pure data: no physics/rendering needed, so it
// can be checked by unit tests - see tests/test_map_layout.c).
const MapSpawn* mapSpawns(size_t* count);
size_t mapSpawnCount(EntityKind kind);
