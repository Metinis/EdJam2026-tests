#include "core/ecs.h"
#include "character/controller.h"
#include "character/footsteps.h"
#include "character/health.h"
#include "core/camera.h"
#include "core/entity_tag.h"
#include "core/game.h"
#include "core/physics.h"
#include "enemy/enemy.h"
#include "enemy/enemy_anim.h"
#include "items/cigarette.h"
#include "player/collector.h"
#include "player/player.h"
#include "player/smoking.h"
#include "weapons/bullethole.h"
#include "weapons/pistol.h"
#include "weapons/pistol_anim.h"

static void defineECSComponents(ecs_world_t* world) {
    ECS_COMPONENT_DEFINE(world, CameraComp);
    ECS_COMPONENT_DEFINE(world, PlayerComp);
    ECS_COMPONENT_DEFINE(world, ControllerComp);
    ECS_COMPONENT_DEFINE(world, HealthComp);
    ECS_COMPONENT_DEFINE(world, CollectorComp);
    ECS_COMPONENT_DEFINE(world, PhysicsComp);
    ECS_COMPONENT_DEFINE(world, TransformComp);
    ECS_COMPONENT_DEFINE(world, PistolComp);
    ECS_COMPONENT_DEFINE(world, PistolAnimComp);
    ECS_COMPONENT_DEFINE(world, Footsteps);
    ECS_COMPONENT_DEFINE(world, BulletHoleComp);
    ECS_COMPONENT_DEFINE(world, EnemyComp);
    ECS_COMPONENT_DEFINE(world, EnemyAnimComp);
    ECS_COMPONENT_DEFINE(world, CigaretteComp);
    ECS_COMPONENT_DEFINE(world, SmokingComp);
    ECS_COMPONENT_DEFINE(world, EntityTagComp);
}

static void defineECSSystems(ecs_world_t* world) {
    ECS_SYSTEM(world, gameInputSystem, EcsOnLoad, 0);

    ECS_SYSTEM(world, controllerSystem, EcsOnUpdate, CameraComp, PhysicsComp, ControllerComp);
    ECS_SYSTEM(world, healthSystem, EcsOnUpdate, HealthComp);
    ECS_SYSTEM(world, healthHudSystem, EcsOnUpdate, HealthComp, PlayerComp);
    ECS_SYSTEM(world, collectorSystem, EcsOnUpdate, CollectorComp, CameraComp, PhysicsComp);
    ECS_SYSTEM(world, physicsStepSystem, EcsOnUpdate, 0);
    ECS_SYSTEM(world, enemyAnimSystem, EcsOnUpdate, EnemyAnimComp);
    ECS_SYSTEM(world, enemySystem, EcsOnUpdate, EnemyComp, EnemyAnimComp, PhysicsComp);
    ECS_SYSTEM(world, enemyRenderSystem, EcsOnUpdate, EnemyAnimComp, EnemyComp, HealthComp,
               TransformComp);
    ECS_SYSTEM(world, cigaretteSystem, EcsOnUpdate, CigaretteComp, TransformComp);

    ECS_SYSTEM(world, updatePhysicsECS, EcsPostUpdate, PhysicsComp, TransformComp);
    ECS_SYSTEM(world, footstepsSystem, EcsPostUpdate, ControllerComp, PhysicsComp, Footsteps);
    ECS_SYSTEM(world, pistolSystem, EcsPostUpdate, PistolComp, PistolAnimComp, PhysicsComp,
               CameraComp);
    ECS_SYSTEM(world, pistolAnimSystem, EcsPostUpdate, PistolAnimComp, ControllerComp, PhysicsComp);
    ECS_SYSTEM(world, smokingSystem, EcsPostUpdate, SmokingComp, CameraComp, PistolAnimComp);
    ECS_SYSTEM(world, smokeSystem, EcsPostUpdate, 0);

    ECS_SYSTEM(world, moveCamera, EcsPreStore, CameraComp, TransformComp);
    ECS_SYSTEM(world, gameLightViewSystem, EcsPreStore, CameraComp);
    ECS_SYSTEM(world, renderBulletHole, EcsPreStore, BulletHoleComp, TransformComp);
}

void ecsRegister(ecs_world_t* world) {
    defineECSComponents(world);
    defineECSSystems(world);
}
