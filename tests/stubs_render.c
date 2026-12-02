// Link-time stubs for the drawing and raylib calls in game code, so the logic can be
// unit tested without raylib or a window. They do nothing useful on purpose.
#include "raylib.h"
#include "core/render.h"
#include "core/ui.h"

void drawPush(DrawPass pass, DrawFn fn, const void* data, size_t size) {
    (void)pass, (void)fn, (void)data, (void)size;
}
int uiPx(f32 frac) {
    return (int)(frac * 720.0f);
}
int uiFont(f32 frac) {
    return (int)(frac * 720.0f);
}

int GetScreenWidth(void) {
    return 1280;
}
int GetScreenHeight(void) {
    return 720;
}
void DrawRectangle(int x, int y, int w, int h, Color c) {
    (void)x, (void)y, (void)w, (void)h, (void)c;
}
void DrawText(const char* t, int x, int y, int s, Color c) {
    (void)t, (void)x, (void)y, (void)s, (void)c;
}
Color Fade(Color c, float a) {
    c.a = (unsigned char)(a * 255.0f);
    return c;
}
const char* TextFormat(const char* text, ...) {
    return text;
}
