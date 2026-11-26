// Unit tests for src/game/weapons/pistol_logic.c  (requirements FR-2, QA-4)
// Technique: decision table over the inputs of pistolTick, plus timing tests
// with varying frame dt for the fire-rate requirement.
#include "test.h"
#include "weapons/pistol_logic.h"

static const PistolInput IDLE = {.animCanFire = true};
static const PistolInput FIRE = {.fire = true, .animCanFire = true};
static const PistolInput RELOAD = {.reload = true, .animCanFire = true};

static PistolComp gun(int ammo, int mags, f32 cooldown) {
    PistolComp p = pistolInit();
    p.ammo = ammo;
    p.magCount = mags;
    p.cooldown = cooldown;
    return p;
}

TEST(init_matches_spec) {
    PistolComp p = pistolInit();
    CHECK_EQ_INT(p.ammo, 13);
    CHECK_EQ_INT(p.magCapacity, 13);
    CHECK_EQ_INT(p.magCount, 13);
    CHECK_NEAR(p.cooldown, 0, 1e-6);
}

// --- Decision table: fire -------------------------------------------------------
// R1 fire, ammo>0, cooldown done, anim ok          -> FIRED, ammo-1, cooldown reset
TEST(r1_fire_when_ready) {
    PistolComp p = gun(5, 2, 0);
    CHECK_EQ_INT(pistolTick(&p, FIRE, 0.016f), PISTOL_EVENT_FIRED);
    CHECK_EQ_INT(p.ammo, 4);
    CHECK_NEAR(p.cooldown, PISTOL_FIRE_INTERVAL, 1e-6);
}
// R2 fire during cooldown                           -> NONE
TEST(r2_no_fire_during_cooldown) {
    PistolComp p = gun(5, 2, 0.1f);
    CHECK_EQ_INT(pistolTick(&p, FIRE, 0.016f), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.ammo, 5);
}
// R3 fire while animation forbids it (reloading)   -> NONE
TEST(r3_no_fire_when_anim_blocks) {
    PistolComp p = gun(5, 2, 0);
    PistolInput in = {.fire = true, .animCanFire = false, .animBusy = true};
    CHECK_EQ_INT(pistolTick(&p, in, 0.016f), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.ammo, 5);
}
// R4 fire with last round                           -> FIRED, ammo 0
TEST(r4_fire_last_round) {
    PistolComp p = gun(1, 2, 0);
    CHECK_EQ_INT(pistolTick(&p, FIRE, 0.016f), PISTOL_EVENT_FIRED);
    CHECK_EQ_INT(p.ammo, 0);
}

// --- Decision table: reload -----------------------------------------------------
// R5 reload pressed, partial mag, mags left         -> RELOADED
TEST(r5_manual_reload) {
    PistolComp p = gun(4, 2, 0);
    CHECK_EQ_INT(pistolTick(&p, RELOAD, 0.016f), PISTOL_EVENT_RELOADED);
    CHECK_EQ_INT(p.ammo, 13);
    CHECK_EQ_INT(p.magCount, 1);
}
// R6 reload pressed with a full magazine            -> NONE (no mag wasted)
TEST(r6_no_reload_when_full) {
    PistolComp p = gun(13, 2, 0);
    CHECK_EQ_INT(pistolTick(&p, RELOAD, 0.016f), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.magCount, 2);
}
// R7 reload pressed with no magazines left          -> NONE
TEST(r7_no_reload_without_mags) {
    PistolComp p = gun(3, 0, 0);
    CHECK_EQ_INT(pistolTick(&p, RELOAD, 0.016f), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.ammo, 3);
}
// R8 empty magazine, mags left, no input            -> auto RELOADED
TEST(r8_auto_reload_when_empty) {
    PistolComp p = gun(0, 2, 0);
    CHECK_EQ_INT(pistolTick(&p, IDLE, 0.016f), PISTOL_EVENT_RELOADED);
    CHECK_EQ_INT(p.ammo, 13);
    CHECK_EQ_INT(p.magCount, 1);
}
// R9 empty and no mags left                         -> NONE (out of ammo, stable)
TEST(r9_out_of_ammo_is_stable) {
    PistolComp p = gun(0, 0, 0);
    CHECK_EQ_INT(pistolTick(&p, FIRE, 0.016f), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(pistolTick(&p, RELOAD, 0.016f), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.ammo, 0);
    CHECK_EQ_INT(p.magCount, 0);
}
// R10 reload while an animation is busy             -> NONE
TEST(r10_no_reload_while_anim_busy) {
    PistolComp p = gun(0, 2, 0);
    PistolInput in = {.reload = true, .animBusy = true};
    CHECK_EQ_INT(pistolTick(&p, in, 0.016f), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.magCount, 2);
}
// R11 fire and reload in the same frame             -> fire wins
TEST(r11_fire_has_priority_over_reload) {
    PistolComp p = gun(5, 2, 0);
    PistolInput in = {.fire = true, .reload = true, .animCanFire = true};
    CHECK_EQ_INT(pistolTick(&p, in, 0.016f), PISTOL_EVENT_FIRED);
    CHECK_EQ_INT(p.magCount, 2);
}

// --- Conservation property: rounds are never created or lost -----------------
TEST(total_rounds_conserved_over_full_play) {
    PistolComp p = pistolInit();
    int fired = 0;
    for (int frame = 0; frame < 100000; ++frame) {
        if (pistolTick(&p, FIRE, 1.0f / 60.0f) == PISTOL_EVENT_FIRED) {
            fired++;
        }
    }
    CHECK_EQ_INT(fired, PISTOL_MAG * (PISTOL_MAG_COUNT + 1));
    CHECK_EQ_INT(p.ammo, 0);
    CHECK_EQ_INT(p.magCount, 0);
}

// --- QA-4: fire rate is limited to one shot per 0.2 s at any frame rate --------
static int shotsInOneSecond(f32 dt) {
    PistolComp p = gun(13, 0, 0); // 13 rounds, enough for 1 s at 5 shots/s
    int shots = 0;
    for (f32 t = 0; t < 1.0f - 1e-6f; t += dt) {
        shots += pistolTick(&p, FIRE, dt) == PISTOL_EVENT_FIRED;
    }
    return shots;
}
TEST(qa4_fire_rate_independent_of_frame_rate) {
    f32 rates[] = {30, 60, 144, 240};
    for (int i = 0; i < 4; ++i) {
        int shots = shotsInOneSecond(1.0f / rates[i]);
        // 1 s / 0.2 s = 5 shots (first shot at t=0); one-frame quantisation may
        // delay a shot, so allow 4..5 but never more than 5.
        CHECK(shots >= 4 && shots <= 5);
    }
}

int main(void) {
    printf("== pistol ==\n");
    RUN(init_matches_spec);
    RUN(r1_fire_when_ready);
    RUN(r2_no_fire_during_cooldown);
    RUN(r3_no_fire_when_anim_blocks);
    RUN(r4_fire_last_round);
    RUN(r5_manual_reload);
    RUN(r6_no_reload_when_full);
    RUN(r7_no_reload_without_mags);
    RUN(r8_auto_reload_when_empty);
    RUN(r9_out_of_ammo_is_stable);
    RUN(r10_no_reload_while_anim_busy);
    RUN(r11_fire_has_priority_over_reload);
    RUN(total_rounds_conserved_over_full_play);
    RUN(qa4_fire_rate_independent_of_frame_rate);
    return TEST_SUMMARY();
}
