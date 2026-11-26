#include "character/health.h"
#include "core/render.h"
#include "core/ui.h"
#include <math.h>
#include <raylib.h>

ECS_COMPONENT_DECLARE(HealthComp);

void healthDamage(ecs_world_t* world, ecs_entity_t e, f32 damage) {
    HealthComp* hc = ecs_get_mut(world, e, HealthComp);
    // Damage must be positive (FR-1); anything else is ignored, so it can never
    // heal past maxHealth (D2) or flash the hurt overlay.
    if (!hc || !(damage > 0.0f)) {
        return;
    }
    hc->health = fmaxf(hc->health - damage, 0.0f);
    hc->hurtTimer = hc->hurtTime;
}

void healthHeal(ecs_world_t* world, ecs_entity_t e, f32 amount) {
    HealthComp* hc = ecs_get_mut(world, e, HealthComp);
    if (!hc || hc->health <= 0.0f) {
        return;
    }
    hc->health = fminf(hc->health + amount, hc->maxHealth);
}

static void drawHurtFlashCb(const void* data) {
    f32 alpha = *(const f32*)data;
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(RED, alpha));
}

static void drawHealthCb(const void* data) {
    f32 health = *(const f32*)data;
    const char* text = TextFormat("HP %.0f", health);
    int fontSize = uiFont(HUD_FONT_H);
    int margin = uiPx(HUD_MARGIN_H);
    DrawText(text, margin, GetScreenHeight() - fontSize - margin, fontSize, WHITE);
}

void healthSystem(ecs_iter_t* it) {
    HealthComp* health = ecs_field(it, HealthComp, 0);

    for (int i = 0; i < it->count; ++i) {
        health[i].hurtTimer = fmaxf(health[i].hurtTimer - it->delta_time, 0.0f);
    }
}

void healthHudSystem(ecs_iter_t* it) {
    HealthComp* health = ecs_field(it, HealthComp, 0);

    for (int i = 0; i < it->count; ++i) {
        if (health[i].hurtTimer > 0.0f) {
            f32 alpha = 0.45f * health[i].hurtTimer / health[i].hurtTime;
            drawPush(PASS_HUD, drawHurtFlashCb, &alpha, sizeof alpha);
        }
        drawPush(PASS_HUD, drawHealthCb, &health[i].health, sizeof health[i].health);
    }
}
