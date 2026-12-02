
#pragma once

#include <stdbool.h>

#include "flecs.h"
#include "raylib.h"
#include "core/debug_ui.h"
#include "core/outcome.h"
#include "core/physics.h"
#include "rlights.h"

typedef struct GameECS {
    ecs_world_t* ecsWorld;
} GameECS;

typedef struct Map {
    Model model;
    BodyHandle body;
} Map;

extern ECS_COMPONENT_DECLARE(TransformComp);
typedef struct TransformComp {
    Vector3 position;
    Vector3 prevPhysPos;
    Vector3 currPhysPos;
} TransformComp;

static inline TransformComp transformAt(Vector3 p) {
    return (TransformComp){.position = p, .prevPhysPos = p, .currPhysPos = p};
}

typedef struct Game {
    Map map;

    GameECS gameECS;
    ecs_entity_t playerEntity;
    bool mouseLocked;

    Physics* physics;
    Arena arena;

    Shader lightShader;
    Light sun;

    DebugUI debugUI;
    DebugUI mapUI;
    bool enemyAIOff;
    bool timerPaused;
    f32 fogDensity;
    Color fogColor;

    Music music;
    Sound shot;
    Sound reload;

    f32 introTimer;
    f32 endTimer;
    GameOutcome outcome; // latched once decided; reset by restart
} Game;

void gameInit(Game* game);
void gameRun(Game* game);
void gameShutdown(Game* game);

void gameInputSystem(ecs_iter_t* it);
void gameLightViewSystem(ecs_iter_t* it);

#define FOG_DENSITY 0.05f
#define FOG_COLOR   (Color){18, 20, 28, 255}
void setWorldEffects(Shader shader, bool on);
void gameApplyFog(Game* game);
bool gameIsPlaying(const Game* game);
