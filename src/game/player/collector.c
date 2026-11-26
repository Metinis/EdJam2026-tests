#include "player/collector.h"
#include "character/health.h"
#include "core/camera.h"
#include "core/game.h"
#include "core/physics.h"
#include "core/render.h"
#include "core/ui.h"
#include "global.h"
#include "items/cigarette.h"
#include "player/smoking.h"
#include "player/withdrawal.h"

ECS_COMPONENT_DECLARE(CollectorComp);

#define COLLECTOR_REACH 1.5f
#define CIGARETTE_HEAL  20.0f

#define CIG_BAR_W     0.208f
#define CIG_BAR_H     0.013f
#define CIG_BAR_Y     0.0185f
#define CIG_BAR_ALPHA 0.5f

static void drawCigTimerCb(const void* data) {
    f32 frac = *(const f32*)data;
    int w = uiPxW(CIG_BAR_W);
    int h = uiPx(CIG_BAR_H);
    int x = (GetScreenWidth() - w) / 2;
    int y = uiPx(CIG_BAR_Y);
    DrawRectangle(x, y, w, h, Fade(BLACK, CIG_BAR_ALPHA));
    DrawRectangle(x, y, (int)(w * frac), h, ColorLerp(RED, WHITE, frac));
    DrawRectangleLines(x, y, w, h, WHITE);
}

static void drawCigarettesCb(const void* data) {
    int count = *(const int*)data;
    const char* text = TextFormat("CIGS %d / %d", count, CIGARETTES_TO_WIN);
    int fontSize = uiFont(HUD_FONT_H);
    int margin = uiPx(HUD_MARGIN_H);
    DrawText(text, margin, GetScreenHeight() - 2 * (fontSize + margin), fontSize, WHITE);
}

static bool tryPickup(ecs_iter_t* it, const CameraComp* cam, BodyHandle self) {
    Physics* physics = g_Ctx.game.physics;
    PhysRayRes hit =
        physicsRaycast(physics, cam->cam.position, cam->forward, COLLECTOR_REACH, self);
    if (!hit.hit) {
        return false;
    }
    ecs_entity_t target = (ecs_entity_t)physicsGetUserData(physics, hit.body);
    if (!target || !ecs_is_alive(it->world, target) || !ecs_has(it->world, target, CigaretteComp)) {
        return false;
    }
    removeCigarette(it->stage, target);
    return true;
}

void collectorSystem(ecs_iter_t* it) {
    CollectorComp* collector = ecs_field(it, CollectorComp, 0);
    CameraComp* cam = ecs_field(it, CameraComp, 1);
    PhysicsComp* phys = ecs_field(it, PhysicsComp, 2);
    f32 dt = it->delta_time;

    for (int i = 0; i < it->count; ++i) {
        bool smoking = ecs_has(it->world, it->entities[i], SmokingComp);
        if (gameIsPlaying(&g_Ctx.game) && !smoking && !g_Ctx.game.timerPaused) {
            collector[i].timer -= dt;
            if (collector[i].timer <= 0.0f) {
                collector[i].timer = 0.0f;
                HealthComp* hc = ecs_get_mut(it->world, it->entities[i], HealthComp);
                if (hc) {
                    hc->health = 0.0f;
                }
            }
        }

        if (IsKeyPressed(KEY_E) && tryPickup(it, &cam[i], phys[i].body)) {
            collector[i].cigarettes++;
            collector[i].timer = CIGARETTE_TIME_LIMIT;
            smokingStart(it->stage, it->entities[i]);
            withdrawalOnSmoke();
            healthHeal(it->world, it->entities[i], CIGARETTE_HEAL);
        }

        f32 timerFrac = collector[i].timer / CIGARETTE_TIME_LIMIT;
        bool active = gameIsPlaying(&g_Ctx.game) && !smoking && !g_Ctx.game.timerPaused;
        withdrawalUpdate(timerFrac, active, dt);
        drawPush(PASS_HUD, drawCigTimerCb, &timerFrac, sizeof timerFrac);
        drawPush(PASS_HUD, drawCigarettesCb, &collector[i].cigarettes,
                 sizeof collector[i].cigarettes);
    }
}
