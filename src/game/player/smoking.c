#include "player/smoking.h"
#include "raylib.h" // before raymath.h and rlgl.h, see pistol.c
#include "raymath.h"
#include "rlgl.h"
#include "core/camera.h"
#include "core/game.h"
#include "core/render.h"
#include "core/util.h"
#include "global.h"
#include "items/cigarette.h"
#include "weapons/pistol_anim.h"
#include <math.h>
#include <raylib.h>

#define SMOKE_DURATION      2.2f
#define SMOKE_EXHALE_START  1.2f
#define SMOKE_EXHALE_END    1.7f
#define SMOKE_EMIT_INTERVAL 0.05f

#define HELD_POS   (Vector3){-0.02f, -0.16f, 0.42f}
#define HELD_DROP  0.35f
#define HELD_YAW   70.0f
#define HELD_PITCH -15.0f
#define HELD_SCALE 1.6f

#define MAX_PUFFS   32
#define SMOKE_COLOR (Color){225, 225, 225, 255}

ECS_COMPONENT_DECLARE(SmokingComp);

typedef struct Puff {
    Vector3 pos;
    Vector3 vel;
    f32 age;
    f32 life;
} Puff;

static struct {
    Texture2D puffTex;
    Puff puffs[MAX_PUFFS];
} s_smoke;

typedef struct HeldPayload {
    PistolAnimComp* pistol;
    f32 raise;
    f32 ember;
} HeldPayload;

typedef struct PuffPayload {
    Camera3D cam;
} PuffPayload;

static f32 phase(f32 t, f32 start, f32 end) {
    f32 x = Clamp((t - start) / (end - start), 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

void smokingLoadAssets(void) {
    s_smoke.puffTex = loadRadialGlowTexture(64, (Color){255, 255, 255, 0});
}

void smokingUnloadAssets(void) {
    if (s_smoke.puffTex.id != 0) {
        UnloadTexture(s_smoke.puffTex);
    }
    s_smoke = (typeof(s_smoke)){0};
}

void smokingStart(ecs_world_t* world, ecs_entity_t player) {
    ecs_set(world, player, SmokingComp, {0});
}

static void emitPuff(Vector3 origin, Vector3 forward) {
    for (int i = 0; i < MAX_PUFFS; ++i) {
        Puff* p = &s_smoke.puffs[i];
        if (p->age < p->life) {
            continue;
        }
        Vector3 jitter = {randf(-0.15f, 0.15f), randf(0.05f, 0.25f), randf(-0.15f, 0.15f)};
        *p = (Puff){
            .pos = origin,
            .vel = Vector3Add(Vector3Scale(forward, randf(0.6f, 1.0f)), jitter),
            .age = 0.0f,
            .life = randf(1.2f, 1.8f),
        };
        return;
    }
}

static void drawHeldCb(const void* data) {
    const HeldPayload* h = (const HeldPayload*)data;
    PistolAnimComp* pistol = h->pistol;

    Vector3 pos = Vector3Add(HELD_POS, pistol->sway);
    pos.y -= (1.0f - h->raise) * HELD_DROP;

    pistolViewmodelBegin(pistol);
    cigaretteDrawModel(pistol->cam, pos, HELD_YAW, HELD_PITCH, HELD_SCALE, h->ember);
    pistolViewmodelEnd(pistol);
}

void smokingSystem(ecs_iter_t* it) {
    SmokingComp* smoking = ecs_field(it, SmokingComp, 0);
    CameraComp* cam = ecs_field(it, CameraComp, 1);
    PistolAnimComp* pistol = ecs_field(it, PistolAnimComp, 2);

    for (int i = 0; i < it->count; ++i) {
        SmokingComp* s = &smoking[i];
        s->time += it->delta_time;
        f32 t = s->time;

        if (t >= SMOKE_DURATION) {
            pistol[i].lower = 0.0f;
            ecs_remove(it->stage, it->entities[i], SmokingComp);
            continue;
        }

        pistol[i].lower = phase(t, 0.0f, 0.3f) - phase(t, 1.1f, 1.6f);

        HeldPayload held = {
            .pistol = &pistol[i],
            .raise = phase(t, 0.2f, 0.5f) - phase(t, 1.0f, 1.3f),
            .ember = phase(t, 0.4f, 0.8f) - phase(t, 0.9f, 1.2f) * 0.7f,
        };
        if (held.raise > 0.0f) {
            drawPush(PASS_OFFSCREEN, drawHeldCb, &held, sizeof held);
        }

        if (t >= SMOKE_EXHALE_START && t <= SMOKE_EXHALE_END) {
            s->emitTimer -= it->delta_time;
            if (s->emitTimer <= 0.0f) {
                s->emitTimer = SMOKE_EMIT_INTERVAL;
                Vector3 fwd = cam[i].forward;
                Vector3 origin = Vector3Add(cam[i].cam.position, Vector3Scale(fwd, 0.4f));
                origin.y -= 0.1f;
                emitPuff(origin, fwd);
            }
        }
    }
}

static void drawPuffsCb(const void* data) {
    const PuffPayload* pp = (const PuffPayload*)data;

    BeginBlendMode(BLEND_ALPHA);
    rlDisableDepthMask();
    for (int i = 0; i < MAX_PUFFS; ++i) {
        const Puff* p = &s_smoke.puffs[i];
        if (p->age >= p->life) {
            continue;
        }
        f32 k = p->age / p->life;
        f32 size = Lerp(0.15f, 0.7f, k);
        f32 alpha = 0.6f * (1.0f - k) * phase(p->age, 0.0f, 0.15f);
        DrawBillboard(pp->cam, s_smoke.puffTex, p->pos, size, Fade(SMOKE_COLOR, alpha));
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
}

void smokeSystem(ecs_iter_t* it) {
    f32 dt = it->delta_time;
    bool any = false;
    for (int i = 0; i < MAX_PUFFS; ++i) {
        Puff* p = &s_smoke.puffs[i];
        if (p->age >= p->life) {
            continue;
        }
        p->age += dt;
        p->pos = Vector3Add(p->pos, Vector3Scale(p->vel, dt));
        p->vel = Vector3Scale(p->vel, 1.0f - fminf(1.5f * dt, 1.0f));
        p->vel.y += 0.15f * dt;
        any = true;
    }

    const CameraComp* cam = ecs_get(it->world, g_Ctx.game.playerEntity, CameraComp);
    if (any && cam && s_smoke.puffTex.id != 0) {
        PuffPayload pp = {cam->cam};
        drawPush(PASS_WORLD, drawPuffsCb, &pp, sizeof pp);
    }
}
