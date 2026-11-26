#include "global.h"

StateCtx g_Ctx;

void stateInit(StateCtx* ctx) {
    gameInit(&ctx->game);
}
