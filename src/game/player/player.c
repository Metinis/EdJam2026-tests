#include "player/player.h"
#include "character/character.h"
#include "character/controller.h"
#include "character/health.h"
#include "core/camera.h"
#include "core/entity_tag.h"
#include "core/game.h"
#include "player/collector.h"

ECS_COMPONENT_DECLARE(PlayerComp);

#define PLAYER_HALF_HEIGHT   0.9f
#define PLAYER_HALF_WIDTH    0.3f
#define PLAYER_SPEED         10.0f
#define PLAYER_JUMP_SPEED    5.0f
#define PLAYER_ACCEL         60.0f
#define PLAYER_DECEL         80.0f
#define PLAYER_AIR_CONTROL   0.3f
#define PLAYER_AIR_ACCEL     1000.0f // bhop
#define PLAYER_AIR_SPEED_CAP 1.5f
#define PLAYER_HEALTH        100.0f
#define PLAYER_HURT_TIME     0.4f

#define PLAYER_STEP_HEIGHT 0.5f
#define PLAYER_STEP_PROBE  0.2f

static const CharacterShape PLAYER_SHAPE = {
    .halfHeight = PLAYER_HALF_HEIGHT,
    .halfWidth = PLAYER_HALF_WIDTH,
    .stepHeight = PLAYER_STEP_HEIGHT,
    .stepProbe = PLAYER_STEP_PROBE,
};

ecs_entity_t makePlayerEntity(Game* game) {
    ecs_world_t* world = game->gameECS.ecsWorld;
    CameraComp camComp = cameraInit();

    ecs_entity_t playerEntity = ecs_new(world);
    ecs_set_ptr(world, playerEntity, CameraComp, &camComp);
    ecs_set(world, playerEntity, PlayerComp, {.placeholder = 0});
    ecs_set(world, playerEntity, EntityTagComp, {ENTITY_PLAYER});

    ControllerComp controller = {
        .speed = PLAYER_SPEED,
        .jumpSpeed = PLAYER_JUMP_SPEED,
        .accel = PLAYER_ACCEL,
        .decel = PLAYER_DECEL,
        .airAccel = PLAYER_AIR_ACCEL,
        .airSpeedCap = PLAYER_AIR_SPEED_CAP,
        .shape = PLAYER_SHAPE,
    };
    ecs_set_ptr(world, playerEntity, ControllerComp, &controller);
    ecs_set(world, playerEntity, HealthComp,
            {.health = PLAYER_HEALTH, .maxHealth = PLAYER_HEALTH, .hurtTime = PLAYER_HURT_TIME});
    ecs_set(world, playerEntity, CollectorComp, {.timer = CIGARETTE_TIME_LIMIT});

    PhysBodyDesc d = physicsBodyDescDefault();
    d.mass = 80.0f; // fat fuck
    d.shape = characterPhysShape(&PLAYER_SHAPE);
    d.position = camComp.cam.position;
    d.allowedDofs = PHYS_DOF_TRANSLATION;
    d.smoothEdges = true;
    BodyHandle h = physicsAddBody(game->physics, &d);

    PhysicsComp physComp = {.body = h};
    ecs_set_ptr(world, playerEntity, PhysicsComp, &physComp);

    TransformComp transformComp = transformAt(camComp.cam.position);
    ecs_set_ptr(world, playerEntity, TransformComp, &transformComp);

    return playerEntity;
}
