#pragma once
#include "flecs.h"
#include "types.h"

extern ECS_COMPONENT_DECLARE(HealthComp);

typedef struct HealthComp {
    f32 health;
    f32 maxHealth;
    f32 hurtTimer;
    f32 hurtTime;
} HealthComp;

void healthDamage(ecs_world_t* world, ecs_entity_t e, f32 damage);
void healthHeal(ecs_world_t* world, ecs_entity_t e, f32 amount);

void healthSystem(ecs_iter_t* it);
void healthHudSystem(ecs_iter_t* it);
