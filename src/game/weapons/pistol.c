#include "weapons/pistol.h"

#include "raymath.h"
#include "core/camera.h"
#include "core/physics.h"
#include "core/render.h"
#include "core/ui.h"
#include "enemy/enemy.h"
#include "global.h"
#include "weapons/bullethole.h"
#include "weapons/pistol_anim.h"
#include <math.h>

ECS_COMPONENT_DECLARE(PistolComp);

#define PISTOL_MAG       13
#define PISTOL_MAG_COUNT 13
#define PISTOL_DAMAGE    25.0f
#define PISTOL_FIRE_INTERVAL 0.2f // seconds between shots

PistolComp pistolInit(void) {
    return (PistolComp){
        .ammo = PISTOL_MAG,
        .magCapacity = PISTOL_MAG,
        .magCount = PISTOL_MAG_COUNT,
    };
}

static void playReloadSound(f32 animSeconds) {
    Sound s = g_Ctx.game.reload;
    f32 pitch = 1.0f;
    if (animSeconds > 0.0f && s.stream.sampleRate > 0) {
        f32 soundLen = (f32)s.frameCount / (f32)s.stream.sampleRate;
        pitch = soundLen / animSeconds;
    }
    SetSoundPitch(s, Clamp(pitch, 0.1f, 4.0f));
    PlaySound(s);
}

static void shoot(ecs_iter_t* it, const CameraComp* cam, BodyHandle self) {
    Game* game = &g_Ctx.game;
    Vector3 lookDir = Vector3Subtract(cam->cam.target, cam->cam.position);
    PhysRayRes hit = physicsRaycast(game->physics, cam->cam.position, lookDir, 100.0f, self);
    if (!hit.hit) {
        return;
    }
    ecs_entity_t target = (ecs_entity_t)physicsGetUserData(game->physics, hit.body);
    if (target && ecs_is_alive(it->world, target) && ecs_has(it->world, target, EnemyComp)) {
        enemyOnShot(it->stage, target, PISTOL_DAMAGE);
    } else {
        spawnBulletHole(it->stage, hit.position, hit.normal);
    }
}

static void pistolDrawAmmo(const PistolComp* pistol) {
    const char* text = TextFormat("%d / %d", pistol->ammo, pistol->magCount);
    int fontSize = uiFont(HUD_FONT_H);
    int margin = uiPx(HUD_MARGIN_H);
    int x = GetScreenWidth() - MeasureText(text, fontSize) - margin;
    int y = GetScreenHeight() - fontSize - margin;
    DrawText(text, x, y, fontSize, WHITE);
}

static void pistolAmmoCb(const void* data) {
    pistolDrawAmmo((const PistolComp*)data);
}

void pistolSystem(ecs_iter_t* it) {
    PistolComp* pistol = ecs_field(it, PistolComp, 0);
    PistolAnimComp* anim = ecs_field(it, PistolAnimComp, 1);
    PhysicsComp* phys = ecs_field(it, PhysicsComp, 2);
    CameraComp* cam = ecs_field(it, CameraComp, 3);
    Game* game = &g_Ctx.game;

    for (int i = 0; i < it->count; ++i) {
        PistolComp* p = &pistol[i];
        bool fire = game->mouseLocked && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        bool reload = IsKeyPressed(KEY_R);

        p->cooldown = fmaxf(p->cooldown - it->delta_time, 0.0f);

        bool canReload = p->magCount > 0 && p->ammo < p->magCapacity;
        if (fire && p->ammo > 0 && p->cooldown <= 0.0f && pistolAnimCanFire(&anim[i])) {
            PlaySound(game->shot);
            pistolAnimPlayFire(&anim[i]);
            p->ammo--;
            p->cooldown = PISTOL_FIRE_INTERVAL;
            shoot(it, &cam[i], phys[i].body);
        } else if ((reload || p->ammo <= 0) && canReload && !pistolAnimBusy(&anim[i])) {
            p->magCount--;
            p->ammo = p->magCapacity;
            playReloadSound(pistolAnimReloadSeconds(&anim[i]));
            pistolAnimPlayReload(&anim[i]);
        }

        drawPush(PASS_HUD, pistolAmmoCb, p, sizeof *p);
    }
}
