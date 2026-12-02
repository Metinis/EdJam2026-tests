#pragma once
#include "flecs.h"
#include "types.h"

extern ECS_COMPONENT_DECLARE(CollectorComp);

typedef struct CollectorComp {
    int cigarettes;
    f32 timer;
} CollectorComp;

#define CIGARETTES_TO_WIN    13
#define CIGARETTE_TIME_LIMIT 30.0f
#define COLLECTOR_REACH      1.5f // pickup ray length (m)

void collectorSystem(ecs_iter_t* it);
