#include "core/util.h"

#include <math.h>

#include "rlgl.h"

#define RANDF_STEPS 1000

f32 randf(f32 lo, f32 hi) {
    return lo + (hi - lo) * (f32)GetRandomValue(0, RANDF_STEPS) / (f32)RANDF_STEPS;
}

f32 horizontalSpeed(Vector3 v) {
    return sqrtf(v.x * v.x + v.z * v.z);
}

void modelSetShader(Model* model, Shader shader) {
    for (int i = 0; i < model->materialCount; ++i) {
        model->materials[i].shader = shader;
    }
}

int findAnimByName(const ModelAnimation* anims, int count, const char* name, const char* tag) {
    for (int i = 0; i < count; ++i) {
        if (TextIsEqual(anims[i].name, name)) {
            return i;
        }
    }
    TraceLog(LOG_WARNING, "%s: no animation named '%s'", tag, name);
    return -1;
}

Texture2D loadRadialGlowTexture(int size, Color outer) {
    Image img = GenImageGradientRadial(size, size, 0.0f, WHITE, outer);
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

void drawBlendedBillboard(Camera3D cam, Texture2D tex, Vector3 pos, f32 size, Color color,
                          int blend) {
    BeginBlendMode(blend);
    rlDisableDepthMask();
    DrawBillboard(cam, tex, pos, size, color);
    rlDrawRenderBatchActive(); // flush before depth writes come back on, otherwise its a square
    rlEnableDepthMask();
    EndBlendMode();
}
