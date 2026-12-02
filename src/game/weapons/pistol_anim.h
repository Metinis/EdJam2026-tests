#pragma once

#include <stdbool.h>

#include "flecs.h"
#include "raylib.h"
#include "types.h"
#include "core/debug_ui.h"

extern ECS_COMPONENT_DECLARE(PistolAnimComp);

typedef struct PistolTuning {
    f32 scale;
    Vector3 rotDeg;
    Vector3 offset;
    f32 fov;
    f32 animFps;
    f32 swayAmount;
    f32 swaySpeed;
    f32 bobSpeed;
    f32 bobX;
    f32 bobY;
    f32 idleSpeed;
    f32 fireSpeed;
    f32 reloadSpeed;
} PistolTuning;

typedef struct PistolAnimComp {
    PistolTuning tuning;

    Model model;
    ModelAnimation* anims;
    int animCount;
    int animIdle;
    int animFire;
    int animReload;
    int current;
    f32 frame;
    bool looping;
    bool paused;

    RenderTexture2D target;
    Camera3D cam;

    Vector3 sway;
    f32 bobTime;
    f32 lower;
} PistolAnimComp;

PistolTuning pistolDefaultTuning(void);

PistolAnimComp pistolAnimLoad(const char* path, Shader lightShader);
void pistolAnimUnload(PistolAnimComp* anim);

bool pistolAnimBusy(const PistolAnimComp* anim);
bool pistolAnimCanFire(const PistolAnimComp* anim);
void pistolAnimPlayFire(PistolAnimComp* anim);
void pistolAnimPlayReload(PistolAnimComp* anim);
f32 pistolAnimReloadSeconds(const PistolAnimComp* anim);

void pistolAnimDebugUI(PistolAnimComp* anim, DebugUI* ui);

void pistolViewmodelBegin(const PistolAnimComp* anim);
void pistolViewmodelEnd(const PistolAnimComp* anim);

void pistolAnimSystem(ecs_iter_t* it);
