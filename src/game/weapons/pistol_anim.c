#include "weapons/pistol_anim.h"

#include "raymath.h"
#include "character/controller.h"
#include "core/game.h"
#include "core/physics.h"
#include "core/render.h"
#include "core/util.h"
#include "global.h"
#include <math.h>

ECS_COMPONENT_DECLARE(PistolAnimComp);

#define PISTOL_ANIM_IDLE   "Pistol_IDLE"
#define PISTOL_ANIM_FIRE   "Pistol_FIRE"
#define PISTOL_ANIM_RELOAD "Pistol_RELOAD"
#define PISTOL_LOWER_DIST  1.5f

PistolTuning pistolDefaultTuning(void) {
    return (PistolTuning){
        .scale = 0.0318f,
        .rotDeg = {0.00f, 0.00f, 0.00f},
        .offset = {0.0000f, -2.0f, 0.5f},
        .fov = 60.0f,
        .animFps = 60.0f,
        .swayAmount = 0.00040f,
        .swaySpeed = 10.00f,
        .bobSpeed = 1.20f,
        .bobX = 0.0100f,
        .bobY = 0.0150f,
        .idleSpeed = 1.0f,
        .fireSpeed = 1.75f,
        .reloadSpeed = 1.25f,
    };
}
static f32 currentClipSpeed(const PistolAnimComp* anim) {
    const PistolTuning* t = &anim->tuning;
    if (anim->current == anim->animFire) {
        return t->fireSpeed;
    }
    if (anim->current == anim->animReload) {
        return t->reloadSpeed;
    }
    return t->idleSpeed;
}
static int findAnim(const PistolAnimComp* anim, const char* name) {
    return findAnimByName(anim->anims, anim->animCount, name, "PISTOL");
}

static void play(PistolAnimComp* anim, int clip, bool loop) {
    if (clip < 0) {
        return;
    }
    anim->current = clip;
    anim->frame = 0.0f;
    anim->looping = loop;
}

bool pistolAnimBusy(const PistolAnimComp* anim) {
    bool playingClip = anim->animIdle >= 0 && anim->current != anim->animIdle;
    return playingClip || anim->lower >= 0.01f;
}

// Firing may interrupt the fire clip itself, but not a reload or a lowered gun.
bool pistolAnimCanFire(const PistolAnimComp* anim) {
    bool idleOrFiring = anim->current == anim->animIdle || anim->current == anim->animFire;
    return idleOrFiring && anim->lower < 0.01f;
}

void pistolAnimPlayFire(PistolAnimComp* anim) {
    play(anim, anim->animFire, false);
}

void pistolAnimPlayReload(PistolAnimComp* anim) {
    play(anim, anim->animReload, false);
}

f32 pistolAnimReloadSeconds(const PistolAnimComp* anim) {
    f32 rate = anim->tuning.animFps * anim->tuning.reloadSpeed;
    if (anim->animReload < 0 || rate <= 0.0f) {
        return 0.0f;
    }
    return (f32)anim->anims[anim->animReload].keyframeCount / rate;
}

static void advanceAnimation(PistolAnimComp* anim, f32 dt) {
    if (anim->animCount == 0 || anim->current < 0) {
        return;
    }

    if (!anim->paused) {
        anim->frame += dt * anim->tuning.animFps * currentClipSpeed(anim);
    }
    f32 frameCount = (f32)anim->anims[anim->current].keyframeCount;

    if (anim->looping) {
        if (anim->frame >= frameCount) {
            anim->frame = fmodf(anim->frame, frameCount);
        }
    } else if (anim->frame >= frameCount - 1.0f) {
        play(anim, anim->animIdle, true);
    }

    UpdateModelAnimation(anim->model, anim->anims[anim->current], anim->frame);
}

static void updateSway(PistolAnimComp* anim, Vector2 mouseDelta, f32 dt) {
    const PistolTuning* t = &anim->tuning;
    Vector3 target = {mouseDelta.x * t->swayAmount, -mouseDelta.y * t->swayAmount, 0.0f};
    anim->sway = Vector3Lerp(anim->sway, target, fminf(t->swaySpeed * dt, 1.0f));
}

static void updateBob(PistolAnimComp* anim, bool grounded, f32 horizontalSpeed, f32 dt) {
    if (grounded && horizontalSpeed > 0.5f) {
        f32 bobDriveSpeed = fminf(horizontalSpeed, 8.0f); // max bob
        anim->bobTime += dt * bobDriveSpeed * anim->tuning.bobSpeed;
    }
}

static Vector3 getBob(const PistolAnimComp* anim) {
    return (Vector3){
        sinf(anim->bobTime) * anim->tuning.bobX,
        fabsf(cosf(anim->bobTime)) * -anim->tuning.bobY,
        0.0f,
    };
}

PistolAnimComp pistolAnimLoad(const char* path, Shader lightShader) {
    PistolAnimComp anim = {0};
    anim.tuning = pistolDefaultTuning();

    anim.model = LoadModel(path);
    anim.anims = LoadModelAnimations(path, &anim.animCount);

    for (int i = 0; i < anim.animCount; ++i) {
        TraceLog(LOG_INFO, "PISTOL: anim %d '%s' (%d frames)", i, anim.anims[i].name,
                 anim.anims[i].keyframeCount);
    }
    modelSetShader(&anim.model, lightShader);

    anim.animIdle = findAnim(&anim, PISTOL_ANIM_IDLE);
    anim.animFire = findAnim(&anim, PISTOL_ANIM_FIRE);
    anim.animReload = findAnim(&anim, PISTOL_ANIM_RELOAD);
    if (anim.animIdle < 0 && anim.animCount > 0) {
        anim.animIdle = 0;
    }
    anim.current = anim.animIdle;
    play(&anim, anim.animIdle, true);

    anim.target = LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
    anim.cam = (Camera3D){
        .position = {0.0f, 0.0f, 0.0f},
        .target = {0.0f, 0.0f, 1.0f},
        .up = {0.0f, 1.0f, 0.0f},
        .fovy = anim.tuning.fov,
        .projection = CAMERA_PERSPECTIVE,
    };

    return anim;
}

void pistolAnimUnload(PistolAnimComp* anim) {
    UnloadRenderTexture(anim->target);
    UnloadModelAnimations(anim->anims, anim->animCount);
    UnloadModel(anim->model);
    *anim = (PistolAnimComp){0};
}

static void pistolAnimRender(PistolAnimComp* anim) {
    if (IsWindowResized()) {
        UnloadRenderTexture(anim->target);
        anim->target = LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
    }

    const PistolTuning* t = &anim->tuning;

    anim->cam.fovy = t->fov;
    anim->model.transform = MatrixRotateXYZ(Vector3Scale(t->rotDeg, DEG2RAD));

    Vector3 position = Vector3Add(Vector3Add(t->offset, anim->sway), getBob(anim));
    position.y -= anim->lower * PISTOL_LOWER_DIST;

    pistolViewmodelBegin(anim);
    ClearBackground(BLANK);
    DrawModel(anim->model, position, t->scale, WHITE);
    pistolViewmodelEnd(anim);
}

void pistolViewmodelBegin(const PistolAnimComp* anim) {
    BeginTextureMode(anim->target);
    BeginMode3D(anim->cam);
    setWorldEffects(anim->model.materials[0].shader, false);
}

void pistolViewmodelEnd(const PistolAnimComp* anim) {
    setWorldEffects(anim->model.materials[0].shader, true);
    EndMode3D();
    EndTextureMode();
}

static void pistolAnimDraw(const PistolAnimComp* anim) {
    Rectangle src = {0.0f, 0.0f, (f32)anim->target.texture.width,
                     -(f32)anim->target.texture.height};
    DrawTextureRec(anim->target.texture, src, (Vector2){0.0f, 0.0f}, WHITE);
}

static void copyTuningToClipboard(const PistolTuning* t) {
    const char* text = TextFormat("    return (PistolTuning){\n"
                                  "        .scale      = %.4ff,\n"
                                  "        .rotDeg     = { %.2ff, %.2ff, %.2ff },\n"
                                  "        .offset     = { %.4ff, %.4ff, %.4ff },\n"
                                  "        .fov        = %.1ff,\n"
                                  "        .animFps    = %.1ff,\n"
                                  "        .swayAmount = %.5ff,\n"
                                  "        .swaySpeed  = %.2ff,\n"
                                  "        .bobSpeed   = %.2ff,\n"
                                  "        .bobX       = %.4ff,\n"
                                  "        .bobY       = %.4ff,\n"
                                  "        .idleSpeed   = %.2ff,\n"
                                  "        .fireSpeed   = %.2ff,\n"
                                  "        .reloadSpeed = %.2ff,\n"
                                  "    };\n",
                                  t->scale, t->rotDeg.x, t->rotDeg.y, t->rotDeg.z, t->offset.x,
                                  t->offset.y, t->offset.z, t->fov, t->animFps, t->swayAmount,
                                  t->swaySpeed, t->bobSpeed, t->bobX, t->bobY);

    SetClipboardText(text);
    TraceLog(LOG_INFO, "PISTOL: tuning copied to clipboard:\n%s", text);
}

void pistolAnimDebugUI(PistolAnimComp* anim, DebugUI* ui) {
    PistolTuning* t = &anim->tuning;

    debugUILabel(ui, "Placement");
    debugUIDrag(ui, "scale", &t->scale, 0.001f);
    debugUIDragVec3(ui, "rotation", &t->rotDeg, 0.5f);
    debugUIDragVec3(ui, "offset", &t->offset, 0.005f);
    debugUISlider(ui, "fov", &t->fov, 30.0f, 110.0f);

    debugUILabel(ui, "Motion");
    debugUIDrag(ui, "sway amount", &t->swayAmount, 0.00001f);
    debugUIDrag(ui, "sway speed", &t->swaySpeed, 0.05f);
    debugUIDrag(ui, "bob speed", &t->bobSpeed, 0.01f);
    debugUIDrag(ui, "bob x", &t->bobX, 0.0005f);
    debugUIDrag(ui, "bob y", &t->bobY, 0.0005f);
    debugUISlider(ui, "idle speed", &t->idleSpeed, 0.1f, 4.0f);
    debugUISlider(ui, "fire speed", &t->fireSpeed, 0.1f, 9999.0f);
    debugUISlider(ui, "reload speed", &t->reloadSpeed, 0.1f, 4.0f);

    debugUILabel(ui, TextFormat("Animation  (clip %d/%d, frame %.0f)", anim->current,
                                anim->animCount, anim->frame));
    debugUISlider(ui, "anim fps", &t->animFps, 1.0f, 120.0f);
    if (debugUIButton(ui, anim->paused ? "Resume animation" : "Pause animation")) {
        anim->paused = !anim->paused;
    }
    if (debugUIButton(ui, "Next clip") && anim->animCount > 0) {
        play(anim, (anim->current + 1) % anim->animCount, true);
    }

    if (debugUIButton(ui, "Reset")) {
        *t = pistolDefaultTuning();
    }
    if (debugUIButton(ui, "Copy values")) {
        copyTuningToClipboard(t);
    }
}

static void pistolOffscreenCb(const void* data) {
    pistolAnimRender(*(PistolAnimComp* const*)data);
}

static void pistolHudCb(const void* data) {
    pistolAnimDraw(*(PistolAnimComp* const*)data);
}

static void pistolDebugPanelCb(const void* data) {
    DebugUI* ui = &g_Ctx.game.debugUI;
    if (debugUIBegin(ui, "Pistol (F1)")) {
        pistolAnimDebugUI(*(PistolAnimComp* const*)data, ui);
    }
    debugUIEnd(ui);
}

void pistolAnimSystem(ecs_iter_t* it) {
    PistolAnimComp* anim = ecs_field(it, PistolAnimComp, 0);
    ControllerComp* ctrl = ecs_field(it, ControllerComp, 1);
    PhysicsComp* phys = ecs_field(it, PhysicsComp, 2);
    Game* game = &g_Ctx.game;
    f32 dt = it->delta_time;

    for (int i = 0; i < it->count; ++i) {
        Vector3 vel = physicsGetVelocity(game->physics, phys[i].body);
        f32 horizSpeed = horizontalSpeed(vel);
        Vector2 mouseDelta = game->mouseLocked ? GetMouseDelta() : (Vector2){0};

        advanceAnimation(&anim[i], dt);
        updateSway(&anim[i], mouseDelta, dt);
        updateBob(&anim[i], ctrl[i].grounded, horizSpeed, dt);

        PistolAnimComp* a = &anim[i];
        drawPush(PASS_OFFSCREEN, pistolOffscreenCb, &a, sizeof a);
        drawPush(PASS_VIEWMODEL, pistolHudCb, &a, sizeof a);
        drawPush(PASS_HUD, pistolDebugPanelCb, &a, sizeof a);
    }
}
