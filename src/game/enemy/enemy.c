#include "enemy/enemy.h"
#include "character/character.h"
#include "character/health.h"
#include "core/entity_tag.h"
#include "core/game.h"
#include "core/render.h"
#include "core/util.h"
#include "enemy/enemy_anim.h"
#include "global.h"

#include <math.h>

ECS_COMPONENT_DECLARE(EnemyComp);

#define ENEMY_HALF_HEIGHT 1.0f
#define ENEMY_HALF_WIDTH  0.5f
#define ENEMY_STEP_HEIGHT 0.5f
#define ENEMY_STEP_PROBE  0.2f

static const CharacterShape ENEMY_SHAPE = {
    .halfHeight = ENEMY_HALF_HEIGHT,
    .halfWidth = ENEMY_HALF_WIDTH,
    .stepHeight = ENEMY_STEP_HEIGHT,
    .stepProbe = ENEMY_STEP_PROBE,
};
#define ENEMY_SPEED      11.5f
#define ENEMY_ACCEL      40.0f
#define ENEMY_TURN_SPEED 540.0f
#define ENEMY_HEALTH     100.0f

#define ENEMY_SIGHT_RANGE     35.0f
#define ENEMY_SIGHT_INTERVAL  0.2f
#define ENEMY_LOSE_SIGHT_TIME 6.0f
#define ENEMY_ATTACK_RANGE    2.2f
#define ENEMY_ATTACK_HEIGHT   1.2f
#define ENEMY_ATTACK_HIT_AT   0.55f
#define ENEMY_ATTACK_DAMAGE   25.0f
#define ENEMY_ATTACK_SPEED    2.3f

#define ENEMY_HIT_SOUND  "resources/sound/enemy_hit.wav"
#define ENEMY_FLASH_TIME 0.15f

static struct {
    Sound hitSound;
} s_assets;

void enemyLoadAssets(Shader lightShader) {
    s_assets.hitSound = LoadSound(ENEMY_HIT_SOUND);
    enemyAnimLoadAssets(lightShader, ENEMY_HALF_HEIGHT);
}

void enemyUnloadAssets(void) {
    if (s_assets.hitSound.frameCount > 0) {
        UnloadSound(s_assets.hitSound);
    }
    enemyAnimUnloadAssets();
    s_assets = (typeof(s_assets)){0};
}

ecs_entity_t spawnEnemy(ecs_world_t* world, Vector3 position) {
    Game* game = &g_Ctx.game;
    ecs_entity_t e = ecs_new(world);
    ecs_set(world, e, EnemyComp, {.state = ENEMY_IDLE});
    ecs_set(world, e, EntityTagComp, {ENTITY_ENEMY});

    EnemyAnimComp anim = enemyAnimInit();
    ecs_set_ptr(world, e, EnemyAnimComp, &anim);
    ecs_set(world, e, HealthComp, {.health = ENEMY_HEALTH, .maxHealth = ENEMY_HEALTH, .hurtTime = ENEMY_FLASH_TIME});

    TransformComp t = transformAt(position);
    ecs_set_ptr(world, e, TransformComp, &t);

    PhysBodyDesc d = physicsBodyDescDefault();
    d.mass = 80.0f; // fat fuck
    d.shape = characterPhysShape(&ENEMY_SHAPE);
    d.position = position;
    d.allowedDofs = PHYS_DOF_TRANSLATION;
    d.smoothEdges = true;
    d.userData = e;
    BodyHandle h = physicsAddBody(game->physics, &d);

    PhysicsComp physComp = {.body = h};
    ecs_set_ptr(world, e, PhysicsComp, &physComp);

    return e;
}

static void enterState(EnemyComp* ec, EnemyAnimComp* anim, EnemyState state) {
    ec->state = state;
    switch (state) {
    case ENEMY_IDLE:
        enemyAnimPlay(anim, ENEMY_CLIP_IDLE, true, 1.0f);
        break;
    case ENEMY_CHASE:
        enemyAnimPlay(anim, ENEMY_CLIP_RUN, true, 1.0f);
        break;
    case ENEMY_HURT:
        enemyAnimPlay(anim, ENEMY_CLIP_SCREAM, false, 1.0f);
        break;
    case ENEMY_ATTACK:
        enemyAnimPlay(anim, ENEMY_CLIP_ATTACK, false, ENEMY_ATTACK_SPEED);
        ec->attackHit = false;
        break;
    }
}

void enemyOnShot(ecs_world_t* world, ecs_entity_t e, f32 damage) {
    EnemyComp* ec = ecs_get_mut(world, e, EnemyComp);
    EnemyAnimComp* anim = ecs_get_mut(world, e, EnemyAnimComp);
    if (!ec || !anim) {
        return;
    }

    healthDamage(world, e, damage);
    const HealthComp* hc = ecs_get(world, e, HealthComp);
    TraceLog(LOG_INFO, "ENEMY: %llu hit, hp %.0f", (unsigned long long)e, hc->health);

    if (s_assets.hitSound.frameCount > 0) {
        SetSoundPitch(s_assets.hitSound, randf(0.9f, 1.1f));
        PlaySound(s_assets.hitSound);
    }

    if (hc->health <= 0.0f) {
        destroyPhysicsEntity(world, e);
        return;
    }

    ec->lostSightTimer = 0.0f;
    if (ec->state == ENEMY_IDLE) {
        enterState(ec, anim, ENEMY_CHASE);
    }
}

typedef struct PlayerInfo {
    bool valid;
    ecs_entity_t entity;
    BodyHandle body;
    Vector3 position;
} PlayerInfo;

static PlayerInfo getPlayer(ecs_world_t* world) {
    PlayerInfo p = {0};
    p.entity = g_Ctx.game.playerEntity;
    const PhysicsComp* pc = p.entity ? ecs_get(world, p.entity, PhysicsComp) : NULL;
    if (!pc) {
        return p;
    }
    p.valid = true;
    p.body = pc->body;
    p.position = physicsGetPosition(g_Ctx.game.physics, pc->body);
    return p;
}

static bool hasLineOfSight(BodyHandle self, Vector3 from, const PlayerInfo* player) {
    Vector3 eye = Vector3Add(from, (Vector3){0.0f, ENEMY_HALF_HEIGHT * 0.7f, 0.0f});
    Vector3 toPlr = Vector3Subtract(player->position, eye);
    f32 dist = Vector3Length(toPlr);
    if (dist > ENEMY_SIGHT_RANGE) {
        return false;
    }
    PhysRayRes hit = physicsRaycast(g_Ctx.game.physics, eye, toPlr, dist + 1.0f, self);
    return hit.hit && hit.body == player->body;
}

static void turnTowards(EnemyComp* ec, Vector3 dir, f32 dt) {
    if (dir.x * dir.x + dir.z * dir.z < 1e-6f) {
        return;
    }
    f32 target = atan2f(dir.x, dir.z) * RAD2DEG;
    f32 diff = fmodf(target - ec->yaw + 540.0f, 360.0f) - 180.0f; // shortest way round
    f32 step = ENEMY_TURN_SPEED * dt;
    ec->yaw = fmodf(ec->yaw + Clamp(diff, -step, step) + 360.0f, 360.0f);
}

static void steer(BodyHandle body, Vector3 desired, f32 dt) {
    Physics* physics = g_Ctx.game.physics;
    Vector3 vel = physicsGetVelocity(physics, body);
    Vector3 horiz = {vel.x, 0.0f, vel.z};
    Vector3 target = {desired.x, 0.0f, desired.z};
    horiz = Vector3MoveTowards(horiz, target, ENEMY_ACCEL * dt);
    vel = (Vector3){horiz.x, vel.y, horiz.z};

    if (Vector3LengthSqr(target) > 0.0f) {
        Vector3 center = physicsGetPosition(physics, body);
        if (characterIsGrounded(physics, body, center, &ENEMY_SHAPE) &&
            characterTryStepUp(physics, body, center, Vector3Normalize(target), &ENEMY_SHAPE)) {
            vel.y = 0.0f;
        }
    }
    physicsSetVelocity(physics, body, vel);
}

static void updateAI(ecs_world_t* world, EnemyComp* ec, EnemyAnimComp* anim, BodyHandle body,
                     Vector3 pos, const PlayerInfo* player, f32 dt) {
    ec->sightCheckTimer -= dt;
    if (ec->sightCheckTimer <= 0.0f) {
        ec->sightCheckTimer = ENEMY_SIGHT_INTERVAL;
        ec->canSeePlayer = hasLineOfSight(body, pos, player);
    }
    ec->lostSightTimer = ec->canSeePlayer ? 0.0f : ec->lostSightTimer + dt;

    Vector3 toPlayer = Vector3Subtract(player->position, pos);
    f32 dy = fabsf(toPlayer.y);
    toPlayer.y = 0.0f;
    f32 dist = Vector3Length(toPlayer);
    Vector3 dir = dist > 1e-4f ? Vector3Scale(toPlayer, 1.0f / dist) : Vector3Zero();

    switch (ec->state) {
    case ENEMY_IDLE:
        steer(body, Vector3Zero(), dt);
        if (ec->canSeePlayer) {
            enterState(ec, anim, ENEMY_HURT);
        }
        break;

    case ENEMY_CHASE:
        turnTowards(ec, dir, dt);
        steer(body, Vector3Scale(dir, ENEMY_SPEED), dt);
        if (dist < ENEMY_ATTACK_RANGE && dy < ENEMY_ATTACK_HEIGHT) {
            enterState(ec, anim, ENEMY_ATTACK);
        } else if (ec->lostSightTimer > ENEMY_LOSE_SIGHT_TIME) {
            enterState(ec, anim, ENEMY_IDLE);
        }
        break;

    case ENEMY_ATTACK:
        turnTowards(ec, dir, dt);
        steer(body, Vector3Zero(), dt);
        if (!ec->attackHit && enemyAnimProgress(anim) >= ENEMY_ATTACK_HIT_AT) {
            ec->attackHit = true;
            if (dist < ENEMY_ATTACK_RANGE * 1.25f && dy < ENEMY_ATTACK_HEIGHT) {
                healthDamage(world, player->entity, ENEMY_ATTACK_DAMAGE);
            }
        }
        if (anim->done) {
            enterState(ec, anim, ENEMY_CHASE);
        }
        break;

    case ENEMY_HURT:
        turnTowards(ec, dir, dt);
        steer(body, Vector3Zero(), dt);
        if (anim->done) {
            enterState(ec, anim, ENEMY_CHASE);
        }
        break;
    }
}

void enemySystem(ecs_iter_t* it) {
    EnemyComp* enemy = ecs_field(it, EnemyComp, 0);
    EnemyAnimComp* anim = ecs_field(it, EnemyAnimComp, 1);
    PhysicsComp* phys = ecs_field(it, PhysicsComp, 2);
    f32 dt = it->delta_time;
    PlayerInfo player = getPlayer(it->world);

    if (!player.valid) {
        return;
    }
    for (int i = 0; i < it->count; ++i) {
        if (g_Ctx.game.enemyAIOff) {
            if (enemy[i].state != ENEMY_IDLE) {
                enterState(&enemy[i], &anim[i], ENEMY_IDLE);
            }
            steer(phys[i].body, Vector3Zero(), dt);
            continue;
        }
        Vector3 pos = physicsGetPosition(g_Ctx.game.physics, phys[i].body);
        updateAI(it->world, &enemy[i], &anim[i], phys[i].body, pos, &player, dt);
    }
}
