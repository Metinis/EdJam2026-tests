// Integration tests: our physics wrapper (src/game/core/physics.c) + the real
// Jolt engine + the arena allocator. Requirements FR-4 (pickup reach), FR-10
// (stability under frame-time spikes) and FR-6 (repeated create/destroy, as on
// every game restart). Needs `make libs`; run with `make test-integration`.
#include "core/game.h"
#include "core/physics.h"
#include "global.h"
#include "test.h"

// physics.c's ECS glue references these; the tests drive the API directly.
StateCtx g_Ctx;
ECS_COMPONENT_DECLARE(TransformComp);

#define REACH        1.5f // COLLECTOR_REACH in player/collector.c
#define CIG_RADIUS   0.5f // sensor radius in items/cigarette.c
#define STEP         (1.0f / 60.0f)

static Arena A;
static Physics* P;

static void setUp(void) {
    A = arena_create();
    P = physicsCreate(&A);
}
static void tearDown(void) {
    physicsDestroy(P);
    arena_free(&A);
}

static BodyHandle addCigarette(Vector3 pos, u64 userData) {
    PhysBodyDesc d = physicsBodyDescDefault();
    d.shape = physShapeSphere(CIG_RADIUS);
    d.position = pos;
    d.motion = PHYS_STATIC;
    d.isSensor = true;
    d.userData = userData;
    return physicsAddBody(P, &d);
}

static PhysRayRes lookForward(f32 reach, BodyHandle ignore) {
    return physicsRaycast(P, (Vector3){0, 0, 0}, (Vector3){0, 0, -1}, reach, ignore);
}

// --- FR-4: pickup reach (boundary values on the distance to the sensor surface) ---
TEST(pickup_ray_hits_cigarette_within_reach) {
    setUp();
    BodyHandle cig = addCigarette((Vector3){0, 0, -1.0f}, 42);
    PhysRayRes r = lookForward(REACH, PHYS_INVALID_BODY);
    CHECK(r.hit);
    CHECK_EQ_INT(r.body, cig);
    CHECK_NEAR(r.distance, 1.0f - CIG_RADIUS, 0.01);
    tearDown();
}
TEST(pickup_reach_boundary) {
    // Surface just inside reach (1.45 m) is hit; just outside (1.55 m) is not.
    setUp();
    addCigarette((Vector3){0, 0, -(REACH - 0.05f + CIG_RADIUS)}, 1);
    CHECK(lookForward(REACH, PHYS_INVALID_BODY).hit);
    tearDown();

    setUp();
    addCigarette((Vector3){0, 0, -(REACH + 0.05f + CIG_RADIUS)}, 1);
    CHECK(!lookForward(REACH, PHYS_INVALID_BODY).hit);
    tearDown();
}
TEST(user_data_maps_body_back_to_entity) {
    setUp();
    u64 entity = 0x1234567890ull;
    BodyHandle cig = addCigarette((Vector3){0, 0, -1.0f}, entity);
    CHECK(physicsGetUserData(P, cig) == entity);
    PhysRayRes r = lookForward(REACH, PHYS_INVALID_BODY);
    CHECK(r.hit && physicsGetUserData(P, r.body) == entity);
    tearDown();
}
TEST(ray_ignores_the_casting_body) {
    // The player's own capsule surrounds the ray origin; without the ignore
    // handle the ray would stop on the player instead of the cigarette.
    setUp();
    PhysBodyDesc d = physicsBodyDescDefault();
    d.shape = physShapeCapsule(0.4f, 0.5f);
    d.motion = PHYS_KINEMATIC;
    BodyHandle self = physicsAddBody(P, &d);
    BodyHandle cig = addCigarette((Vector3){0, 0, -1.0f}, 7);

    PhysRayRes withIgnore = lookForward(REACH, self);
    CHECK(withIgnore.hit && withIgnore.body == cig);
    PhysRayRes without = lookForward(REACH, PHYS_INVALID_BODY);
    CHECK(without.hit && without.body == self);
    tearDown();
}

// --- Physics stepping -------------------------------------------------------------
TEST(dropped_sphere_comes_to_rest_on_floor) {
    setUp();
    physicsAddFloor(P, (Vector3){0, -0.5f, 0}, (Vector3){10, 0.5f, 10});
    BodyHandle ball = physicsAddSphere(P, (Vector3){0, 5, 0}, 0.5f);
    for (int i = 0; i < 180; ++i) physicsStep(P, STEP); // 3 s
    CHECK_NEAR(physicsGetPosition(P, ball).y, 0.5f, 0.05);
    tearDown();
}
TEST(fr10_large_frame_spike_is_clamped) {
    // A 1 s hitch must run at most 0.25 s of simulation (15 fixed steps).
    setUp();
    physicsStep(P, 1.0f);
    int steps = physicsGetStepsThisFrame(P);
    CHECK(steps >= 14 && steps <= 15);
    tearDown();
}
TEST(fr10_spikes_do_not_tunnel_through_floor) {
    // Repeated hitches while a body falls fast onto a 1 m thick floor.
    setUp();
    physicsAddFloor(P, (Vector3){0, -0.5f, 0}, (Vector3){10, 0.5f, 10});
    BodyHandle ball = physicsAddSphere(P, (Vector3){0, 20, 0}, 0.5f);
    physicsSetVelocity(P, ball, (Vector3){0, -40, 0});
    f32 minY = 1e9f;
    for (int i = 0; i < 20; ++i) {
        physicsStep(P, i % 2 ? 1.0f : 0.25f);
        f32 y = physicsGetPosition(P, ball).y;
        minY = y < minY ? y : minY;
    }
    CHECK(minY > 0.0f); // never ended up inside/below the floor
    tearDown();
}
// "Steps this frame" is used by updatePhysicsECS to decide whether to advance the
// interpolation window. Regression test for D5 (was XFAIL until LO4): it was never
// reset, so after the first step every frame looked like a step frame.
// The step count must also be per call: the clamp test above relies on it.
TEST(steps_this_frame_resets_when_no_step_runs) {
    setUp();
    physicsStep(P, STEP);         // one fixed step runs
    physicsStep(P, STEP / 4.0f);  // 240 Hz frame: not enough time for a step
    CHECK_EQ_INT(physicsGetStepsThisFrame(P), 0);
    tearDown();
}

// --- Added after integration coverage (LO4 G5) showed these paths unexercised ----
TEST(fr4_removed_cigarette_is_no_longer_hit) {
    // removeCigarette -> destroyPhysicsEntity -> physicsRemoveBody: a collected
    // pickup must not be collectable a second time.
    setUp();
    BodyHandle cig = addCigarette((Vector3){0, 0, -1.0f}, 9);
    CHECK(lookForward(REACH, PHYS_INVALID_BODY).hit);
    physicsRemoveBody(P, cig);
    CHECK(!lookForward(REACH, PHYS_INVALID_BODY).hit);
    tearDown();
}
TEST(fr6_teleport_places_body_and_clears_motion) {
    // mapLayoutSpawn places the player with physicsTeleport + zero velocity.
    setUp();
    BodyHandle ball = physicsAddSphere(P, (Vector3){0, 5, 0}, 0.5f);
    physicsSetVelocity(P, ball, (Vector3){3, 0, 0});
    CHECK_NEAR(physicsGetVelocity(P, ball).x, 3.0f, 1e-4);
    physicsTeleport(P, ball, (Vector3){10, 2, -4});
    physicsSetVelocity(P, ball, (Vector3){0, 0, 0});
    Vector3 p = physicsGetPosition(P, ball);
    CHECK_NEAR(p.x, 10, 1e-4);
    CHECK_NEAR(p.y, 2, 1e-4);
    CHECK_NEAR(p.z, -4, 1e-4);
    CHECK_NEAR(physicsGetVelocity(P, ball).x, 0, 1e-4);
    tearDown();
}
TEST(interpolation_alpha_is_fraction_of_a_step) {
    // physicsGetAlpha feeds render interpolation (see D5): after half a fixed
    // step of leftover time it must be ~0.5, and always within [0, 1).
    setUp();
    physicsStep(P, STEP * 1.5f);
    CHECK_NEAR(physicsGetAlpha(P), 0.5f, 1e-3);
    for (int i = 0; i < 50; ++i) {
        physicsStep(P, 0.0037f * (f32)(i % 7));
        f32 a = physicsGetAlpha(P);
        CHECK(a >= 0.0f && a < 1.0f);
    }
    tearDown();
}
TEST(impulse_changes_velocity_of_dynamic_body) {
    setUp();
    PhysBodyDesc d = physicsBodyDescDefault();
    d.gravityFactor = 0.0f;
    d.mass = 2.0f;
    BodyHandle b = physicsAddBody(P, &d);
    physicsAddImpulse(P, b, (Vector3){4, 0, 0}); // dv = J / m = 2 m/s
    CHECK_NEAR(physicsGetVelocity(P, b).x, 2.0f, 1e-3);
    Quaternion q = physicsGetRotation(P, b);
    CHECK_NEAR(q.w, 1.0f, 1e-4); // spawned unrotated
    tearDown();
}

// --- FR-6: repeated world creation/destruction (every restart does this) ---------
// Soak test: with 0 failures in n independent cycles, the "rule of three" gives a
// 95% upper confidence bound of 3/n on the per-restart failure probability
// (n = 300 -> p_fail <= 1%, the LO4 target).
#define RESTART_CYCLES 300
TEST(fr6_physics_survives_repeated_restarts) {
    for (int i = 0; i < RESTART_CYCLES; ++i) {
        setUp();
        CHECK(P != NULL);
        addCigarette((Vector3){0, 0, -1}, (u64)i);
        CHECK(lookForward(REACH, PHYS_INVALID_BODY).hit);
        physicsStep(P, STEP);
        tearDown();
    }
}

int main(void) {
    printf("== physics (integration, Jolt) ==\n");
    RUN(pickup_ray_hits_cigarette_within_reach);
    RUN(pickup_reach_boundary);
    RUN(user_data_maps_body_back_to_entity);
    RUN(ray_ignores_the_casting_body);
    RUN(dropped_sphere_comes_to_rest_on_floor);
    RUN(fr10_large_frame_spike_is_clamped);
    RUN(fr10_spikes_do_not_tunnel_through_floor);
    RUN(steps_this_frame_resets_when_no_step_runs);
    RUN(fr4_removed_cigarette_is_no_longer_hit);
    RUN(fr6_teleport_places_body_and_clears_motion);
    RUN(interpolation_alpha_is_fraction_of_a_step);
    RUN(impulse_changes_velocity_of_dynamic_body);
    RUN(fr6_physics_survives_repeated_restarts);
    printf("   FR-6 soak: %d restart cycles -> p_fail <= %.2f%% (95%%, rule of three) if 0 failed\n",
           RESTART_CYCLES, 300.0 / RESTART_CYCLES);
    return TEST_SUMMARY();
}
