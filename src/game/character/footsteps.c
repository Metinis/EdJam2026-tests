#include "character/footsteps.h"

#include "character/controller.h"
#include "core/physics.h"
#include "core/util.h"
#include "global.h"

ECS_COMPONENT_DECLARE(Footsteps);

#define FOOTSTEP_MIN_SPEED  1.5f
#define FOOTSTEP_RUN_SPEED  7.0f
#define FOOTSTEP_RUN_DELAY  0.30f
#define FOOTSTEP_WALK_DELAY 0.40f

Footsteps footstepsLoad(const char* pathFmt) {
    Footsteps fs = {.last = -1};
    for (int i = 0; i < FOOTSTEP_COUNT; ++i) {
        fs.samples[i] = LoadSound(TextFormat(pathFmt, i + 1));
    }
    return fs;
}

void footstepsUnload(Footsteps* fs) {
    for (int i = 0; i < FOOTSTEP_COUNT; ++i) {
        UnloadSound(fs->samples[i]);
    }
    *fs = (Footsteps){0};
}

static void playStep(Footsteps* fs) {
    int idx = GetRandomValue(0, FOOTSTEP_COUNT - 1);
    if (idx == fs->last) {
        idx = (idx + 1 + GetRandomValue(0, FOOTSTEP_COUNT - 2)) % FOOTSTEP_COUNT;
    }
    fs->last = idx;

    Sound s = fs->samples[idx];
    SetSoundVolume(s, randf(0.35f, 0.5f));
    SetSoundPitch(s, randf(0.95f, 1.05f));
    PlaySound(s);
}

void footstepsUpdate(Footsteps* fs, bool grounded, f32 horizontalSpeed, f32 dt) {
    bool landed = grounded && !fs->wasGrounded;
    fs->wasGrounded = grounded;

    if (landed) {
        playStep(fs);
        fs->timer = horizontalSpeed > FOOTSTEP_RUN_SPEED ? FOOTSTEP_RUN_DELAY : FOOTSTEP_WALK_DELAY;
        return;
    }

    if (!grounded) {
        return;
    }

    if (horizontalSpeed < FOOTSTEP_MIN_SPEED) {
        fs->timer = 0.0f;
        return;
    }

    fs->timer -= dt;
    if (fs->timer <= 0.0f) {
        playStep(fs);
        fs->timer = horizontalSpeed > FOOTSTEP_RUN_SPEED ? FOOTSTEP_RUN_DELAY : FOOTSTEP_WALK_DELAY;
    }
}

void footstepsSystem(ecs_iter_t* it) {
    ControllerComp* ctrl = ecs_field(it, ControllerComp, 0);
    PhysicsComp* phys = ecs_field(it, PhysicsComp, 1);
    Footsteps* fs = ecs_field(it, Footsteps, 2);

    for (int i = 0; i < it->count; ++i) {
        Vector3 vel = physicsGetVelocity(g_Ctx.game.physics, phys[i].body);
        footstepsUpdate(&fs[i], ctrl[i].grounded, horizontalSpeed(vel), it->delta_time);
    }
}
