
#include "core/debug_ui.h"

#include "raymath.h"
#include "core/ui.h"

#define UI_WIDTH_H      0.315f
#define UI_PAD_H        0.0074f
#define UI_ROW_H_H      0.0204f
#define UI_LABEL_W_H    0.102f
#define UI_FONT_H       0.0093f
#define UI_TITLE_FONT_H 0.0148f
#define UI_TEXT_INSET_H 0.0037f
#define UI_TEXT_TOP_H   0.0056f

#define UI_WIDTH      ((f32)uiPx(UI_WIDTH_H))
#define UI_PAD        ((f32)uiPx(UI_PAD_H))
#define UI_ROW_H      ((f32)uiPx(UI_ROW_H_H))
#define UI_LABEL_W    ((f32)uiPx(UI_LABEL_W_H))
#define UI_FONT       uiFont(UI_FONT_H)
#define UI_TITLE_FONT uiFont(UI_TITLE_FONT_H)
#define UI_TITLE_H    UI_ROW_H
#define UI_TEXT_INSET ((f32)uiPx(UI_TEXT_INSET_H))
#define UI_TEXT_TOP   ((f32)uiPx(UI_TEXT_TOP_H))

static const Color UI_BG = {20, 22, 28, 220};
static const Color UI_FIELD = {45, 48, 58, 255};
static const Color UI_FIELD_HOT = {65, 70, 85, 255};
static const Color UI_ACCENT = {90, 150, 240, 255};
static const Color UI_TEXT = {225, 228, 235, 255};

static Rectangle fieldRect(const DebugUI* ui) {
    f32 x = ui->pos.x + UI_PAD + UI_LABEL_W;
    return (Rectangle){x, ui->cursorY, UI_WIDTH - UI_LABEL_W - UI_PAD * 2.0f,
                       UI_ROW_H - UI_TEXT_INSET};
}

static void drawLabel(const DebugUI* ui, const char* label) {
    DrawText(label, (int)(ui->pos.x + UI_PAD), (int)(ui->cursorY + UI_TEXT_INSET), UI_FONT,
             UI_TEXT);
}

static f32 dragSpeedModifier(void) {
    if (IsKeyDown(KEY_LEFT_SHIFT)) {
        return 0.1f;
    }
    if (IsKeyDown(KEY_LEFT_CONTROL)) {
        return 10.0f;
    }
    return 1.0f;
}

static bool handleDrag(DebugUI* ui, int id, Rectangle field, f32 value) {
    Vector2 mouse = GetMousePosition();

    if (ui->activeId < 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mouse, field)) {
        ui->activeId = id;
        ui->dragStartValue = value;
        ui->dragStartMouseX = mouse.x;
    }
    if (ui->activeId == id && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        ui->activeId = -1;
    }
    return ui->activeId == id;
}

static Color fieldColor(const DebugUI* ui, int id, Rectangle field) {
    bool hot = ui->activeId == id || CheckCollisionPointRec(GetMousePosition(), field);
    return hot ? UI_FIELD_HOT : UI_FIELD;
}

f32 debugUIWidth(void) {
    return UI_WIDTH;
}

DebugUI debugUICreate(Vector2 pos) {
    return (DebugUI){.open = false, .pos = pos, .activeId = -1};
}

bool debugUIBegin(DebugUI* ui, const char* title) {
    if (!ui->open) {
        return false;
    }

    ui->nextId = 0;
    ui->cursorY = ui->pos.y + UI_TITLE_H;

    DrawRectangleRec(ui->panel, UI_BG);
    DrawText(title, (int)(ui->pos.x + UI_PAD), (int)(ui->pos.y + UI_TEXT_TOP), UI_TITLE_FONT,
             UI_ACCENT);
    return true;
}

void debugUIEnd(DebugUI* ui) {
    if (!ui->open) {
        ui->activeId = -1;
        return;
    }
    ui->panel = (Rectangle){ui->pos.x, ui->pos.y, UI_WIDTH, ui->cursorY - ui->pos.y + UI_PAD};
}

bool debugUIWantsMouse(const DebugUI* ui) {
    if (!ui->open) {
        return false;
    }
    return ui->activeId >= 0 || CheckCollisionPointRec(GetMousePosition(), ui->panel);
}

void debugUILabel(DebugUI* ui, const char* text) {
    DrawText(text, (int)(ui->pos.x + UI_PAD), (int)(ui->cursorY + UI_TEXT_TOP), UI_FONT, UI_ACCENT);
    ui->cursorY += UI_ROW_H;
}

bool debugUIDrag(DebugUI* ui, const char* label, f32* value, f32 speed) {
    int id = ui->nextId++;
    Rectangle field = fieldRect(ui);
    bool changed = false;

    if (handleDrag(ui, id, field, *value)) {
        f32 dx = GetMousePosition().x - ui->dragStartMouseX;
        f32 newValue = ui->dragStartValue + dx * speed * dragSpeedModifier();
        if (newValue != *value) {
            *value = newValue;
            changed = true;
        }
    }

    drawLabel(ui, label);
    DrawRectangleRec(field, fieldColor(ui, id, field));
    DrawText(TextFormat("%.4f", *value), (int)(field.x + UI_TEXT_TOP),
             (int)(field.y + UI_TEXT_INSET), UI_FONT, UI_TEXT);

    ui->cursorY += UI_ROW_H;
    return changed;
}

bool debugUIDragVec3(DebugUI* ui, const char* label, Vector3* value, f32 speed) {
    bool changed = false;
    changed |= debugUIDrag(ui, TextFormat("%s.x", label), &value->x, speed);
    changed |= debugUIDrag(ui, TextFormat("%s.y", label), &value->y, speed);
    changed |= debugUIDrag(ui, TextFormat("%s.z", label), &value->z, speed);
    return changed;
}

bool debugUISlider(DebugUI* ui, const char* label, f32* value, f32 min, f32 max) {
    int id = ui->nextId++;
    Rectangle field = fieldRect(ui);
    bool changed = false;

    if (handleDrag(ui, id, field, *value)) {
        f32 dx = GetMousePosition().x - ui->dragStartMouseX;
        f32 perPixel = (max - min) / field.width;
        f32 newValue = Clamp(ui->dragStartValue + dx * perPixel * dragSpeedModifier(), min, max);
        if (newValue != *value) {
            *value = newValue;
            changed = true;
        }
    }

    f32 t = (max > min) ? (*value - min) / (max - min) : 0.0f;

    drawLabel(ui, label);
    DrawRectangleRec(field, fieldColor(ui, id, field));
    DrawRectangleRec(
        (Rectangle){field.x, field.y, field.width * Clamp(t, 0.0f, 1.0f), field.height},
        ColorAlpha(UI_ACCENT, 0.5f));
    DrawText(TextFormat("%.2f", *value), (int)(field.x + UI_TEXT_TOP),
             (int)(field.y + UI_TEXT_INSET), UI_FONT, UI_TEXT);

    ui->cursorY += UI_ROW_H;
    return changed;
}

bool debugUIButton(DebugUI* ui, const char* label) {
    ui->nextId++;
    Rectangle button = {ui->pos.x + UI_PAD, ui->cursorY, UI_WIDTH - UI_PAD * 2.0f,
                        UI_ROW_H - UI_TEXT_INSET};
    bool hot = CheckCollisionPointRec(GetMousePosition(), button);
    bool click = hot && ui->activeId < 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    DrawRectangleRec(button, hot ? UI_ACCENT : UI_FIELD);
    int textW = MeasureText(label, UI_FONT);
    DrawText(label, (int)(button.x + (button.width - (f32)textW) * 0.5f),
             (int)(button.y + UI_TEXT_INSET), UI_FONT, UI_TEXT);

    ui->cursorY += UI_ROW_H;
    return click;
}
