#pragma once

#include "raylib.h"
#include "types.h"

f32 randf(f32 lo, f32 hi);
f32 horizontalSpeed(Vector3 v);

void modelSetShader(Model* model, Shader shader);
int findAnimByName(const ModelAnimation* anims, int count, const char* name, const char* tag);

Texture2D loadRadialGlowTexture(int size, Color outer);
void drawBlendedBillboard(Camera3D cam, Texture2D tex, Vector3 pos, f32 size, Color color,
                          int blend);
