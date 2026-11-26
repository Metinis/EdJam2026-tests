#include "weapons/bullethole.h"

#include "raymath.h"
#include "core/game.h"
#include "core/render.h"

#define BULLETHOLE_RADIUS   0.04f
#define BULLETHOLE_LIFETIME 20.0f
#define BULLETHOLE_OFFSET   0.002f
#define BULLETHOLE_DEPTH    0.002f

ECS_COMPONENT_DECLARE(BulletHoleComp);

typedef struct BulletHoleDraw {
    Vector3 position;
    Vector3 normal;
} BulletHoleDraw;

static void drawBulletHoleCb(const void* data) {
    const BulletHoleDraw* h = data;
    Vector3 start = Vector3Add(h->position, Vector3Scale(h->normal, BULLETHOLE_OFFSET));
    Vector3 end = Vector3Add(start, Vector3Scale(h->normal, BULLETHOLE_DEPTH));
    DrawCylinderEx(start, end, BULLETHOLE_RADIUS, BULLETHOLE_RADIUS, 12, (Color){20, 20, 20, 255});
}

ecs_entity_t spawnBulletHole(ecs_world_t* world, Vector3 point, Vector3 normal) {
    ecs_entity_t e = ecs_new(world);
    ecs_set(world, e, BulletHoleComp, {.normal = Vector3Normalize(normal), .age = 0.0f});
    TransformComp t = transformAt(point);
    ecs_set_ptr(world, e, TransformComp, &t);
    return e;
}

void renderBulletHole(ecs_iter_t* it) {
    BulletHoleComp* hole = ecs_field(it, BulletHoleComp, 0);
    TransformComp* transform = ecs_field(it, TransformComp, 1);

    for (int i = 0; i < it->count; ++i) {
        hole[i].age += it->delta_time;
        if (hole[i].age > BULLETHOLE_LIFETIME) {
            ecs_delete(it->stage, it->entities[i]);
            continue;
        }

        BulletHoleDraw d = {transform[i].position, hole[i].normal};
        drawPush(PASS_WORLD, drawBulletHoleCb, &d, sizeof d);
    }
}
