#pragma once

#include "flecs.h"

typedef enum EntityKind {
    ENTITY_PLAYER,
    ENTITY_ENEMY,
    ENTITY_CIGARETTE,
    ENTITY_KIND_COUNT,
} EntityKind;

extern ECS_COMPONENT_DECLARE(EntityTagComp);

typedef struct EntityTagComp {
    EntityKind kind;
} EntityTagComp;

const char* entityKindEnumName(EntityKind kind);
const char* entityKindLabel(EntityKind kind);
