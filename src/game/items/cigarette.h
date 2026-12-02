#pragma once
#include "types.h"
#include <flecs.h>
#include <raylib.h>
#include <raymath.h>

#define CIGARETTE_RADIUS 0.5f // pickup sensor sphere (m)

extern ECS_COMPONENT_DECLARE(CigaretteComp);

typedef struct CigaretteComp {
    int placeholder;
} CigaretteComp;

void cigaretteLoadAssets(Shader lightShader);
void cigaretteUnloadAssets(void);

ecs_entity_t spawnCigarette(ecs_world_t* world, Vector3 position);

void cigaretteSystem(ecs_iter_t* it);

void removeCigarette(ecs_world_t* world, ecs_entity_t e);

void cigaretteDrawModel(Camera3D cam, Vector3 pos, f32 yawDeg, f32 pitchDeg, f32 scale, f32 ember);
