#include "core/ui.h"

#include <math.h>

#include "raylib.h"

#define UI_MIN_FONT 10

static int scaled(f32 frac, int extent) {
    int px = (int)roundf(frac * (f32)extent);
    return px > 0 ? px : 1;
}

int uiPx(f32 frac) {
    return scaled(frac, GetScreenHeight());
}

int uiPxW(f32 frac) {
    return scaled(frac, GetScreenWidth());
}

int uiFont(f32 frac) {
    int px = uiPx(frac);
    return px > UI_MIN_FONT ? px : UI_MIN_FONT;
}
