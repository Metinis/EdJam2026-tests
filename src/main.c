#include "raylib.h"
#include "rlgl.h"
#include "core/game.h"
#include "global.h"

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>

static void webFrame(void) {
    gameRun(&g_Ctx.game);
}
#endif

int main(void) {
    // SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);

    SetConfigFlags(FLAG_VSYNC_HINT);

    InitWindow(1280, 720, "Friday the 13th");
    InitAudioDevice();

#if !defined(PLATFORM_WEB)
    ToggleBorderlessWindowed();
    // ToggleFullscreen();
#endif
    stateInit(&g_Ctx);
    Game* game = &g_Ctx.game;

#if defined(PLATFORM_WEB)
    (void)game;
    emscripten_set_main_loop(webFrame, 0, 1);
#else
    while (!WindowShouldClose()) {
        gameRun(game);
    }
#endif

    CloseWindow();
    return 0;
}
