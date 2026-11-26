// Link-time stubs for the rendering/UI/raylib symbols referenced by game code
// under test. They let gameplay logic (e.g. character/health.c) be unit tested
// without building raylib or opening a window. None of these are exercised by
// the tests' oracles; they only satisfy the linker.
#include "core/render.h"
#include "core/ui.h"
#include "raylib.h"

void drawPush(DrawPass pass, DrawFn fn, const void* data, size_t size) {
    (void)pass, (void)fn, (void)data, (void)size;
}
int uiPx(f32 frac) { return (int)(frac * 720.0f); }
int uiFont(f32 frac) { return (int)(frac * 720.0f); }

int GetScreenWidth(void) { return 1280; }
int GetScreenHeight(void) { return 720; }
void DrawRectangle(int x, int y, int w, int h, Color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void DrawText(const char* t, int x, int y, int s, Color c) { (void)t, (void)x, (void)y, (void)s, (void)c; }
Color Fade(Color c, float a) { c.a = (unsigned char)(a * 255.0f); return c; }
const char* TextFormat(const char* text, ...) { return text; }
