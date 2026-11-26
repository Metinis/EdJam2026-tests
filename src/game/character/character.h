#pragma once
#include "types.h"
#include "core/physics.h"
#include <stdbool.h>

typedef struct CharacterShape {
    f32 halfHeight;
    f32 halfWidth;
    f32 stepHeight;
    f32 stepProbe;
} CharacterShape;

static inline PhysShape characterPhysShape(const CharacterShape* s) {
    return physShapeBox((Vector3){s->halfWidth, s->halfHeight, s->halfWidth});
}

bool characterIsGrounded(Physics* p, BodyHandle body, Vector3 center, const CharacterShape* s);
bool characterHasFootSupport(Physics* p, BodyHandle body, Vector3 center, const CharacterShape* s);

bool characterSnapToGround(Physics* p, BodyHandle body, Vector3 center, f32 horizontalMove,
                           const CharacterShape* s);
bool characterTryStepUp(Physics* p, BodyHandle body, Vector3 center, Vector3 moveDir,
                        const CharacterShape* s);
