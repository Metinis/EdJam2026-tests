#pragma once

#include <stdbool.h>

#include "raylib.h"
#include "types.h"

void shadowsInit(Shader lightShader, Vector3 lightDir, f32 maxDistance);
void shadowsSetMaxDistance(f32 maxDistance);
void shadowsUnload(void);
void shadowsRender(Camera3D cam);
void shadowsDrawModel(Model model, Vector3 pos, Vector3 axis, f32 angleDeg, Vector3 scale);

void shadowsSetEnabled(bool on);
bool shadowsEnabled(void);
void shadowsSetDebug(bool on);
bool shadowsDebug(void);
void shadowsSetViewmodel(bool viewmodel);
