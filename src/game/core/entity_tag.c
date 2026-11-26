#include "core/entity_tag.h"

ECS_COMPONENT_DECLARE(EntityTagComp);

static const char* ENUM_NAMES[ENTITY_KIND_COUNT] = {
    [ENTITY_PLAYER] = "ENTITY_PLAYER",
    [ENTITY_ENEMY] = "ENTITY_ENEMY",
    [ENTITY_CIGARETTE] = "ENTITY_CIGARETTE",
};

static const char* LABELS[ENTITY_KIND_COUNT] = {
    [ENTITY_PLAYER] = "player",
    [ENTITY_ENEMY] = "enemy",
    [ENTITY_CIGARETTE] = "cigarette",
};

const char* entityKindEnumName(EntityKind kind) {
    return kind < ENTITY_KIND_COUNT ? ENUM_NAMES[kind] : "ENTITY_UNKNOWN";
}

const char* entityKindLabel(EntityKind kind) {
    return kind < ENTITY_KIND_COUNT ? LABELS[kind] : "unknown";
}
