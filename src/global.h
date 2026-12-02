#pragma once
#include "core/camera.h"
#include "core/game.h"

typedef struct StateCtx {
    Game game;
} StateCtx;

extern StateCtx g_Ctx;

void stateInit(StateCtx* ctx);
