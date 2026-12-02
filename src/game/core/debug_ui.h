
#pragma once

#include <stdbool.h>

#include "raylib.h"
#include "types.h"

typedef struct DebugUI {
    bool open;
    Vector2 pos;

    f32 cursorY;
    int nextId;
    Rectangle panel;

    int activeId;
    f32 dragStartValue;
    f32 dragStartMouseX;
} DebugUI;

DebugUI debugUICreate(Vector2 pos);
f32 debugUIWidth(void);

bool debugUIBegin(DebugUI* ui, const char* title);
void debugUIEnd(DebugUI* ui);

bool debugUIWantsMouse(const DebugUI* ui);

void debugUILabel(DebugUI* ui, const char* text);

bool debugUIDrag(DebugUI* ui, const char* label, f32* value, f32 speed);
bool debugUIDragVec3(DebugUI* ui, const char* label, Vector3* value, f32 speed);

bool debugUISlider(DebugUI* ui, const char* label, f32* value, f32 min, f32 max);

bool debugUIButton(DebugUI* ui, const char* label);
