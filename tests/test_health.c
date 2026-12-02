// Unit tests for src/game/character/health.c, requirement FR-1.
// They run on a real flecs world with no window, and the drawing calls are stubs.
#include "character/health.h"
#include "test.h"

#define HURT_TIME 0.4f // how long the red hurt flash lasts

static ecs_world_t* W;

static ecs_entity_t mkActor(f32 hp, f32 maxHp) {
    ecs_entity_t e = ecs_new(W);
    ecs_set(W, e, HealthComp,
            {.health = hp, .maxHealth = maxHp, .hurtTimer = 0, .hurtTime = HURT_TIME});
    return e;
}

static const HealthComp* hc(ecs_entity_t e) {
    return ecs_get(W, e, HealthComp);
}

TEST(damage_partial_reduces_hp) {
    ecs_entity_t e = mkActor(100, 100);
    healthDamage(W, e, 25);
    CHECK_NEAR(hc(e)->health, 75, FLOAT_TOL);
}

TEST(damage_exactly_to_zero) {
    ecs_entity_t e = mkActor(25, 100);
    healthDamage(W, e, 25);
    CHECK_NEAR(hc(e)->health, 0, FLOAT_TOL);
}

TEST(damage_overkill_clamps_at_zero) {
    ecs_entity_t e = mkActor(10, 100);
    healthDamage(W, e, 1000); // far more than the HP left
    CHECK_NEAR(hc(e)->health, 0, FLOAT_TOL);
}

TEST(damage_starts_hurt_timer) {
    ecs_entity_t e = mkActor(100, 100);
    healthDamage(W, e, 1);
    CHECK_NEAR(hc(e)->hurtTimer, HURT_TIME, FLOAT_TOL);
}

TEST(damage_on_entity_without_health_is_noop) {
    ecs_entity_t e = ecs_new(W);
    healthDamage(W, e, 25);
    CHECK(!ecs_has(W, e, HealthComp));
}

// Regression tests for D2, fixed in LO4. Damage of 0 or less is ignored.
TEST(negative_damage_never_exceeds_max) {
    ecs_entity_t e = mkActor(100, 100);
    healthDamage(W, e, -50);
    CHECK(hc(e)->health <= hc(e)->maxHealth);
}

TEST(non_positive_damage_is_ignored) {
    ecs_entity_t e = mkActor(60, 100);
    healthDamage(W, e, 0);
    healthDamage(W, e, -5);
    CHECK_NEAR(hc(e)->health, 60, FLOAT_TOL);
    CHECK_NEAR(hc(e)->hurtTimer, 0, FLOAT_TOL);
}

TEST(heal_partial_increases_hp) {
    ecs_entity_t e = mkActor(50, 100);
    healthHeal(W, e, 20);
    CHECK_NEAR(hc(e)->health, 70, FLOAT_TOL);
}

TEST(heal_caps_at_max) {
    ecs_entity_t e = mkActor(90, 100);
    healthHeal(W, e, 20);
    CHECK_NEAR(hc(e)->health, 100, FLOAT_TOL);
}

TEST(heal_at_max_stays_at_max) {
    ecs_entity_t e = mkActor(100, 100);
    healthHeal(W, e, 20);
    CHECK_NEAR(hc(e)->health, 100, FLOAT_TOL);
}

TEST(heal_when_dead_does_nothing) {
    ecs_entity_t e = mkActor(0, 100);
    healthHeal(W, e, 20);
    CHECK_NEAR(hc(e)->health, 0, FLOAT_TOL);
}

// FR-1 says "HP <= 0", so a negative HP counts as dead too. Added after "<=" -> "=="
// in healthHeal survived the systematic mutants.
TEST(heal_with_negative_hp_does_nothing) {
    ecs_entity_t e = mkActor(-5, 100);
    healthHeal(W, e, 20);
    CHECK_NEAR(hc(e)->health, -5, FLOAT_TOL);
}

// healthSystem, run through the flecs scheduler
TEST(hurt_timer_decays_and_clamps_at_zero) {
    ecs_entity_t e = mkActor(100, 100);
    healthDamage(W, e, 1);

    f32 dt = 0.1f; // one tick, shorter than the flash
    ecs_progress(W, dt);
    CHECK_NEAR(hc(e)->hurtTimer, HURT_TIME - dt, FLOAT_TOL);

    ecs_progress(W, 2 * HURT_TIME); // longer than the whole flash
    CHECK_NEAR(hc(e)->hurtTimer, 0.0, FLOAT_TOL);
}

int main(void) {
    W = ecs_init();
    ECS_COMPONENT_DEFINE(W, HealthComp);
    ECS_SYSTEM(W, healthSystem, EcsOnUpdate, HealthComp);

    printf("== health ==\n");
    RUN(damage_partial_reduces_hp);
    RUN(damage_exactly_to_zero);
    RUN(damage_overkill_clamps_at_zero);
    RUN(damage_starts_hurt_timer);
    RUN(damage_on_entity_without_health_is_noop);
    RUN(negative_damage_never_exceeds_max);
    RUN(non_positive_damage_is_ignored);
    RUN(heal_partial_increases_hp);
    RUN(heal_caps_at_max);
    RUN(heal_at_max_stays_at_max);
    RUN(heal_when_dead_does_nothing);
    RUN(heal_with_negative_hp_does_nothing);
    RUN(hurt_timer_decays_and_clamps_at_zero);

    int rc = TEST_SUMMARY();
    ecs_fini(W);
    return rc;
}
