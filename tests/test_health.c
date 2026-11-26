// Unit tests for src/game/character/health.c  (requirement FR-1)
// Technique: equivalence partitioning + boundary-value analysis on HP.
// Runs against a real (headless) flecs world; raylib/render are link-time stubs.
#include "character/health.h"
#include "test.h"

static ecs_world_t* W;

static ecs_entity_t mkActor(f32 hp, f32 maxHp) {
    ecs_entity_t e = ecs_new(W);
    ecs_set(W, e, HealthComp, {.health = hp, .maxHealth = maxHp, .hurtTimer = 0, .hurtTime = 0.4f});
    return e;
}
static const HealthComp* hc(ecs_entity_t e) { return ecs_get(W, e, HealthComp); }

// --- healthDamage ------------------------------------------------------------
TEST(damage_partial_reduces_hp) {
    ecs_entity_t e = mkActor(100, 100);
    healthDamage(W, e, 25); // enemy hit
    CHECK_NEAR(hc(e)->health, 75, 1e-6);
}
TEST(damage_exactly_to_zero) {
    ecs_entity_t e = mkActor(25, 100);
    healthDamage(W, e, 25);
    CHECK_NEAR(hc(e)->health, 0, 1e-6);
}
TEST(damage_overkill_clamps_at_zero) {
    ecs_entity_t e = mkActor(10, 100);
    healthDamage(W, e, 1000);
    CHECK_NEAR(hc(e)->health, 0, 1e-6);
}
TEST(damage_starts_hurt_timer) {
    ecs_entity_t e = mkActor(100, 100);
    healthDamage(W, e, 1);
    CHECK_NEAR(hc(e)->hurtTimer, 0.4, 1e-6);
}
TEST(damage_on_entity_without_health_is_noop) {
    ecs_entity_t e = ecs_new(W);
    healthDamage(W, e, 25); // must not crash
    CHECK(!ecs_has(W, e, HealthComp));
}
// Regression test for D2 (was XFAIL until LO4). Spec decision: damage <= 0 is
// invalid input and is ignored, so it can neither heal nor flash.
TEST(negative_damage_never_exceeds_max) {
    ecs_entity_t e = mkActor(100, 100);
    healthDamage(W, e, -50);
    CHECK(hc(e)->health <= hc(e)->maxHealth);
}
TEST(non_positive_damage_is_ignored) {
    ecs_entity_t e = mkActor(60, 100);
    healthDamage(W, e, 0);
    healthDamage(W, e, -5);
    CHECK_NEAR(hc(e)->health, 60, 1e-6);
    CHECK_NEAR(hc(e)->hurtTimer, 0, 1e-6); // no hurt flash either
}

// --- healthHeal --------------------------------------------------------------
TEST(heal_partial_increases_hp) {
    ecs_entity_t e = mkActor(50, 100);
    healthHeal(W, e, 20); // cigarette pickup
    CHECK_NEAR(hc(e)->health, 70, 1e-6);
}
TEST(heal_caps_at_max) {
    ecs_entity_t e = mkActor(90, 100);
    healthHeal(W, e, 20);
    CHECK_NEAR(hc(e)->health, 100, 1e-6);
}
TEST(heal_at_max_stays_at_max) {
    ecs_entity_t e = mkActor(100, 100);
    healthHeal(W, e, 20);
    CHECK_NEAR(hc(e)->health, 100, 1e-6);
}
TEST(heal_when_dead_does_nothing) {
    ecs_entity_t e = mkActor(0, 100);
    healthHeal(W, e, 20);
    CHECK_NEAR(hc(e)->health, 0, 1e-6);
}

// --- healthSystem (integration with the flecs scheduler) ----------------------
TEST(hurt_timer_decays_and_clamps_at_zero) {
    ecs_entity_t e = mkActor(100, 100);
    healthDamage(W, e, 1);
    ecs_progress(W, 0.1f);
    CHECK_NEAR(hc(e)->hurtTimer, 0.3, 1e-5);
    ecs_progress(W, 1.0f);
    CHECK_NEAR(hc(e)->hurtTimer, 0.0, 1e-6);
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
    RUN(hurt_timer_decays_and_clamps_at_zero);

    int rc = TEST_SUMMARY();
    ecs_fini(W);
    return rc;
}
