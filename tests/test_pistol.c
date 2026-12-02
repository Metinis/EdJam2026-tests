// Unit tests for src/game/weapons/pistol_logic.c, requirements FR-2 and QA-4.
// Decision table over pistolTick's inputs, plus fire-rate timing at several frame rates.
#include "test.h"
#include "weapons/pistol_logic.h"

static const PistolInput IDLE = {.animCanFire = true};
static const PistolInput FIRE = {.fire = true, .animCanFire = true};
static const PistolInput RELOAD = {.reload = true, .animCanFire = true};

#define FRAME    (1.0f / 60.0f)
#define TIME_TOL 1e-4f // float slack when comparing shot gaps

// A pistol in a given state, for example PISTOL(.ammo = 5, .magCount = 2).
// Unset fields are 0, so there are no spare magazines and no cooldown.
#define PISTOL(...) ((PistolComp){.magCapacity = PISTOL_MAG, __VA_ARGS__})

// The one test that checks FR-2's stated numbers, 13 rounds and 13 magazines. Every
// other test reads the constants, so retuning the pistol only changes this test.
TEST(init_matches_spec) {
    PistolComp p = pistolInit();
    CHECK_EQ_INT(p.ammo, 13);
    CHECK_EQ_INT(p.magCapacity, 13);
    CHECK_EQ_INT(p.magCount, 13);
    CHECK_NEAR(p.cooldown, 0, FLOAT_TOL);
}

TEST(r1_fire_when_ready) {
    PistolComp p = PISTOL(.ammo = 5, .magCount = 2);
    CHECK_EQ_INT(pistolTick(&p, FIRE, FRAME), PISTOL_EVENT_FIRED);
    CHECK_EQ_INT(p.ammo, 4);
    CHECK_NEAR(p.cooldown, PISTOL_FIRE_INTERVAL, FLOAT_TOL);
}

TEST(r2_no_fire_during_cooldown) {
    PistolComp p = PISTOL(.ammo = 5, .magCount = 2, .cooldown = PISTOL_FIRE_INTERVAL / 2);
    CHECK_EQ_INT(pistolTick(&p, FIRE, FRAME), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.ammo, 5);
}

TEST(r3_no_fire_when_anim_blocks) {
    PistolComp p = PISTOL(.ammo = 5, .magCount = 2);
    PistolInput in = {.fire = true, .animCanFire = false, .animBusy = true};
    CHECK_EQ_INT(pistolTick(&p, in, FRAME), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.ammo, 5);
}

TEST(r4_fire_last_round) {
    PistolComp p = PISTOL(.ammo = 1, .magCount = 2);
    CHECK_EQ_INT(pistolTick(&p, FIRE, FRAME), PISTOL_EVENT_FIRED);
    CHECK_EQ_INT(p.ammo, 0);
}

TEST(r5_manual_reload) {
    PistolComp p = PISTOL(.ammo = 4, .magCount = 2);
    CHECK_EQ_INT(pistolTick(&p, RELOAD, FRAME), PISTOL_EVENT_RELOADED);
    CHECK_EQ_INT(p.ammo, PISTOL_MAG);
    CHECK_EQ_INT(p.magCount, 1);
}

TEST(r6_no_reload_when_full) {
    PistolComp p = PISTOL(.ammo = PISTOL_MAG, .magCount = 2);
    CHECK_EQ_INT(pistolTick(&p, RELOAD, FRAME), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.magCount, 2);
}

TEST(r7_no_reload_without_mags) {
    PistolComp p = PISTOL(.ammo = 3);
    CHECK_EQ_INT(pistolTick(&p, RELOAD, FRAME), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.ammo, 3);
}

TEST(r8_auto_reload_when_empty) {
    PistolComp p = PISTOL(.ammo = 0, .magCount = 2);
    CHECK_EQ_INT(pistolTick(&p, IDLE, FRAME), PISTOL_EVENT_RELOADED);
    CHECK_EQ_INT(p.ammo, PISTOL_MAG);
    CHECK_EQ_INT(p.magCount, 1);
}

TEST(r9_out_of_ammo_is_stable) {
    PistolComp p = PISTOL(.ammo = 0);
    CHECK_EQ_INT(pistolTick(&p, FIRE, FRAME), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(pistolTick(&p, RELOAD, FRAME), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.ammo, 0);
    CHECK_EQ_INT(p.magCount, 0);
}

TEST(r10_no_reload_while_anim_busy) {
    PistolComp p = PISTOL(.ammo = 0, .magCount = 2);
    PistolInput in = {.reload = true, .animBusy = true};
    CHECK_EQ_INT(pistolTick(&p, in, FRAME), PISTOL_EVENT_NONE);
    CHECK_EQ_INT(p.magCount, 2);
}

TEST(r11_fire_has_priority_over_reload) {
    PistolComp p = PISTOL(.ammo = 5, .magCount = 2);
    PistolInput in = {.fire = true, .reload = true, .animCanFire = true};
    CHECK_EQ_INT(pistolTick(&p, in, FRAME), PISTOL_EVENT_FIRED);
    CHECK_EQ_INT(p.magCount, 2);
}

TEST(total_rounds_conserved_over_full_play) {
    PistolComp p = pistolInit();
    int frames = (int)(10 * 60 / FRAME); // ten minutes of holding fire, far more than needed
    int fired = 0;
    for (int frame = 0; frame < frames; ++frame) {
        if (pistolTick(&p, FIRE, FRAME) == PISTOL_EVENT_FIRED) {
            fired++;
        }
    }

    CHECK_EQ_INT(fired, PISTOL_MAG * (PISTOL_MAG_COUNT + 1));
    CHECK_EQ_INT(p.ammo, 0);
    CHECK_EQ_INT(p.magCount, 0);
}

// QA-4. Shots are PISTOL_FIRE_INTERVAL apart, at most one frame late, at any frame rate.
TEST(qa4_fire_rate_independent_of_frame_rate) {
    f32 fps[] = {30, 60, 144, 240}; // common screen refresh rates
    for (usize i = 0; i < LEN(fps); ++i) {
        f32 dt = 1.0f / fps[i];
        int maxFrames = (int)(60 / dt); // a minute of holding fire
        PistolComp p = PISTOL(.ammo = PISTOL_MAG);
        int shots = 0;
        int lastShotFrame = 0;

        for (int frame = 0; frame < maxFrames && p.ammo > 0; ++frame) {
            if (pistolTick(&p, FIRE, dt) != PISTOL_EVENT_FIRED) {
                continue;
            }
            if (shots++ > 0) {
                f32 gap = (f32)(frame - lastShotFrame) * dt;
                CHECK(gap >= PISTOL_FIRE_INTERVAL - TIME_TOL);
                CHECK(gap <= PISTOL_FIRE_INTERVAL + dt + TIME_TOL);
            }
            lastShotFrame = frame;
        }

        CHECK_EQ_INT(shots, PISTOL_MAG);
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
