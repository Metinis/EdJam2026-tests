#include "core/render.h"
#include "core/profile.h"
#include "core/shadows.h"
#include "core/ui.h"

#include <stdint.h>
#include <string.h>

#define DRAW_MAX_CMDS   1024
#define DRAW_DATA_BYTES (64 * 1024)
#define DRAW_DATA_ALIGN 16

#define CROSSHAIR_SIZE_H  0.0074f
#define CROSSHAIR_GAP_H   0.0028f
#define CROSSHAIR_THICK_H 0.0019f

typedef struct DrawCmd {
    DrawFn fn;
    size_t offset;
} DrawCmd;

typedef struct Renderer {
    DrawCmd cmds[PASS_COUNT][DRAW_MAX_CMDS];
    int count[PASS_COUNT];
    _Alignas(DRAW_DATA_ALIGN) unsigned char data[DRAW_DATA_BYTES];
    size_t dataUsed;
} Renderer;

static Renderer s_renderer;
static Color    s_clearColor = BLACK;

void renderSetClearColor(Color color) {
    s_clearColor = color;
}

void drawPush(DrawPass pass, DrawFn fn, const void* data, size_t size) {
    Renderer* r = &s_renderer;

    if (r->count[pass] >= DRAW_MAX_CMDS) {
        TraceLog(LOG_WARNING, "RENDER: pass %d full, dropping draw call", pass);
        return;
    }

    size_t offset = SIZE_MAX;
    if (data && size > 0) {
        offset = (r->dataUsed + DRAW_DATA_ALIGN - 1) & ~(size_t)(DRAW_DATA_ALIGN - 1);
        if (offset + size > DRAW_DATA_BYTES) {
            TraceLog(LOG_WARNING, "RENDER: draw data buffer full, dropping draw call");
            return;
        }
        memcpy(&r->data[offset], data, size);
        r->dataUsed = offset + size;
    }

    r->cmds[pass][r->count[pass]++] = (DrawCmd){.fn = fn, .offset = offset};
}

void drawRunPass(DrawPass pass) {
    Renderer* r = &s_renderer;
    profileBegin((ProfSection)pass);
    for (int i = 0; i < r->count[pass]; ++i) {
        const DrawCmd* c = &r->cmds[pass][i];
        c->fn(c->offset == SIZE_MAX ? NULL : &r->data[c->offset]);
    }
    profileEnd((ProfSection)pass);
}

static void drawCrosshair(void) {
    int size = uiPx(CROSSHAIR_SIZE_H);
    int gap = uiPx(CROSSHAIR_GAP_H);
    int thickness = uiPx(CROSSHAIR_THICK_H);
    Color color = WHITE;

    int cx = GetScreenWidth() / 2;
    int cy = GetScreenHeight() / 2;

    DrawRectangle(cx - gap - size, cy - thickness / 2, size, thickness, color);
    DrawRectangle(cx + gap, cy - thickness / 2, size, thickness, color);
    DrawRectangle(cx - thickness / 2, cy - gap - size, thickness, size, color);
    DrawRectangle(cx - thickness / 2, cy + gap, thickness, size, color);
}

void renderFrame(Camera3D camera) {
    shadowsRender(camera);
    drawRunPass(PASS_OFFSCREEN);

    BeginDrawing();
    ClearBackground(s_clearColor);

    BeginMode3D(camera);
    drawRunPass(PASS_WORLD);
    EndMode3D();

    drawRunPass(PASS_SCREEN_FX);
    drawRunPass(PASS_VIEWMODEL);
    drawRunPass(PASS_HUD);
    drawCrosshair();
    DrawFPS(10, 10);

    profileBegin(PROF_PRESENT);
    EndDrawing();
    profileEnd(PROF_PRESENT);

    memset(s_renderer.count, 0, sizeof s_renderer.count);
    s_renderer.dataUsed = 0;
}
