#pragma once

#include <stddef.h>

#include "raylib.h"

typedef enum DrawPass {
    PASS_SHADOW,
    PASS_OFFSCREEN,
    PASS_WORLD,
    PASS_SCREEN_FX,
    PASS_VIEWMODEL, // first-person weapon/hands, under all HUD text
    PASS_HUD,
    PASS_COUNT,
} DrawPass;

typedef void (*DrawFn)(const void* data);

void drawPush(DrawPass pass, DrawFn fn, const void* data, size_t size);

void drawRunPass(DrawPass pass);
void renderSetClearColor(Color color);
void renderFrame(Camera3D camera);
