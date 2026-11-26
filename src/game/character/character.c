#include "character/character.h"
#include "raymath.h"
#include <math.h>

#define CHARACTER_WALKABLE_NORMAL_Y 0.65f
#define CHARACTER_FOOT_INSET        1.0f
#define CHARACTER_GROUND_PROBE      0.1f
#define CHARACTER_STEP_CLEARANCE    0.05f

static const Vector3 UP = {0.0f, 1.0f, 0.0f};
static const Vector3 DOWN = {0.0f, -1.0f, 0.0f};

static bool isBlockedAtAnkle(Physics* p, BodyHandle body, Vector3 center, Vector3 moveDir,
                             const CharacterShape* s) {
    f32 feetY = center.y - s->halfHeight;
    f32 reach = s->halfWidth + s->stepProbe;
    Vector3 low = {center.x, feetY + 0.05f, center.z};
    PhysRayRes hit = physicsRaycast(p, low, moveDir, reach, body);
    return hit.hit && hit.normal.y <= CHARACTER_WALKABLE_NORMAL_Y;
}

static bool isClearAtStepHeight(Physics* p, BodyHandle body, Vector3 center, Vector3 moveDir,
                                const CharacterShape* s) {
    f32 feetY = center.y - s->halfHeight;
    f32 reach = s->halfWidth + s->stepProbe;
    Vector3 high = {center.x, feetY + s->stepHeight, center.z};
    return !physicsRaycast(p, high, moveDir, reach, body).hit;
}

static bool findStepTop(Physics* p, BodyHandle body, Vector3 center, Vector3 moveDir,
                        const CharacterShape* s, f32* outRise) {
    f32 feetY = center.y - s->halfHeight;
    f32 reach = s->halfWidth + s->stepProbe;
    Vector3 high = {center.x, feetY + s->stepHeight, center.z};
    Vector3 above = Vector3Add(high, Vector3Scale(moveDir, reach));
    PhysRayRes top = physicsRaycast(p, above, DOWN, s->stepHeight, body);

    if (!top.hit || top.normal.y < CHARACTER_WALKABLE_NORMAL_Y) {
        return false;
    }

    f32 rise = top.position.y - feetY;
    if (rise <= 0.0f || rise > s->stepHeight) {
        return false;
    }

    *outRise = rise;
    return true;
}

static bool hasHeadroom(Physics* p, BodyHandle body, Vector3 center, f32 rise,
                        const CharacterShape* s) {
    return !physicsRaycast(p, center, UP, s->halfHeight + rise, body).hit;
}

bool characterIsGrounded(Physics* p, BodyHandle body, Vector3 center, const CharacterShape* s) {
    PhysRayRes ground = physicsRaycast(p, center, DOWN, s->halfHeight + 0.1f, body);
    return ground.hit && ground.normal.y > CHARACTER_WALKABLE_NORMAL_Y;
}

bool characterHasFootSupport(Physics* p, BodyHandle body, Vector3 center, const CharacterShape* s) {
    static const Vector2 CORNERS[] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    f32 inset = s->halfWidth * CHARACTER_FOOT_INSET;
    for (size_t i = 0; i < sizeof CORNERS / sizeof CORNERS[0]; ++i) {
        Vector3 from = {center.x + CORNERS[i].x * inset, center.y, center.z + CORNERS[i].y * inset};
        PhysRayRes hit = physicsRaycast(p, from, DOWN, s->halfHeight + CHARACTER_GROUND_PROBE, body);
        if (hit.hit && hit.normal.y > CHARACTER_WALKABLE_NORMAL_Y) {
            return true;
        }
    }
    return false;
}

// Keeps a walking character glued to stairs/slopes going down instead of
// launching off each step. Reaches one step height plus however far the
// character moved sideways this frame, so fast movement down stairs still sticks.
bool characterSnapToGround(Physics* p, BodyHandle body, Vector3 center, f32 horizontalMove,
                           const CharacterShape* s) {
    f32 reach = s->halfHeight + s->stepHeight + fmaxf(horizontalMove, 0.0f);
    PhysRayRes ground = physicsRaycast(p, center, DOWN, reach, body);
    if (!ground.hit || ground.normal.y <= CHARACTER_WALKABLE_NORMAL_Y) {
        return false;
    }
    f32 drop = (center.y - s->halfHeight) - ground.position.y;
    if (drop <= 0.0f) {
        return false;
    }
    Vector3 snapped = center;
    snapped.y = ground.position.y + s->halfHeight + CHARACTER_STEP_CLEARANCE * 0.5f;
    physicsTeleport(p, body, snapped);
    return true;
}

bool characterTryStepUp(Physics* p, BodyHandle body, Vector3 center, Vector3 moveDir,
                        const CharacterShape* s) {
    if (Vector3LengthSqr(moveDir) == 0.0f) {
        return false;
    }
    if (!isBlockedAtAnkle(p, body, center, moveDir, s)) {
        return false;
    }
    if (!isClearAtStepHeight(p, body, center, moveDir, s)) {
        return false;
    }

    f32 rise = 0.0f;
    if (!findStepTop(p, body, center, moveDir, s, &rise)) {
        return false;
    }
    if (!hasHeadroom(p, body, center, rise, s)) {
        return false;
    }

    Vector3 lifted = center;
    lifted.y += rise + CHARACTER_STEP_CLEARANCE; // tiny gap so we dont start the next frame touching the step
    physicsTeleport(p, body, lifted);
    return true;
}
