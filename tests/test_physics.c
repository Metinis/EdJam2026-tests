// Integration tests for src/game/core/physics.c with the real Jolt engine and the arena,
// requirements FR-4, FR-6 and FR-10. Run `make libs` once, then `make test-integration`.
#include "core/game.h"
#include "core/physics.h"
#include "global.h"
#include "items/cigarette.h"
#include "player/collector.h"
#include "test.h"
#include <float.h>

// physics.c's ECS code refers to these. The tests call the physics API directly.
StateCtx g_Ctx;
ECS_COMPONENT_DECLARE(TransformComp);

// How close counts as equal for values from Jolt.
#define JOLT_TOL   1e-4  // values read back as stored, Jolt uses 32-bit floats
#define SOLVER_TOL 1e-3  // values the solver computes, such as impulses
#define RAY_TOL    0.01f // ray hit distance is accurate to about 1 cm
#define REST_TOL   0.05f // a resting ball can sit a few cm into or above the floor

#define BALL_RADIUS 0.5f
#define CIG_DIST    1.0f  // where most tests put the cigarette, well inside the reach
#define EDGE        0.05f // how far inside or outside the reach the boundary tests go
#define ANY_ENTITY  1     // entity id for tests that don't look at it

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

// 20 x 20 m floor, 1 m thick, top surface at y = 0.
static void addFloor(void) {
    physicsAddFloor(P, (Vector3){0, -0.5f, 0}, (Vector3){10, 0.5f, 10});
}

// A static sensor sphere, like the cigarettes in the level.
static BodyHandle addCigarette(Vector3 pos, u64 entity) {
    PhysBodyDesc d = physicsBodyDescDefault();
    d.shape = physShapeSphere(CIGARETTE_RADIUS);
    d.position = pos;
    d.motion = PHYS_STATIC;
    d.isSensor = true;
    d.userData = entity;
    return physicsAddBody(P, &d);
}

// The point `dist` metres in front of the player, who looks along -z.
static Vector3 ahead(f32 dist) {
    return (Vector3){0, 0, -dist};
}

// The player's pickup ray, from the origin straight ahead.
static PhysRayRes lookForward(f32 reach, BodyHandle ignore) {
    return physicsRaycast(P, (Vector3){0, 0, 0}, ahead(1), reach, ignore);
}

// The ray stops at the cigarette's near surface, one radius before its centre.
TEST(pickup_ray_hits_cigarette_within_reach) {
    setUp();
    BodyHandle cig = addCigarette(ahead(CIG_DIST), ANY_ENTITY);

    PhysRayRes r = lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY);
    CHECK(r.hit);
    CHECK_EQ_INT(r.body, cig);
    CHECK_NEAR(r.distance, CIG_DIST - CIGARETTE_RADIUS, RAY_TOL);
    tearDown();
}

// A cigarette just inside the reach is hit, and one just outside is not.
TEST(pickup_reach_boundary) {
    setUp();
    addCigarette(ahead(COLLECTOR_REACH - EDGE + CIGARETTE_RADIUS), ANY_ENTITY);
    CHECK(lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY).hit);
    tearDown();

    setUp();
    addCigarette(ahead(COLLECTOR_REACH + EDGE + CIGARETTE_RADIUS), ANY_ENTITY);
    CHECK(!lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY).hit);
    tearDown();
}

// The game stores the flecs entity id in the body, and a ray hit must give it back.
TEST(user_data_maps_body_back_to_entity) {
    setUp();
    u64 entity = 0x1234567890ull; // uses more than 32 bits, so a cut-down id would show
    BodyHandle cig = addCigarette(ahead(CIG_DIST), entity);
    CHECK(physicsGetUserData(P, cig) == entity);

    PhysRayRes r = lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY);
    CHECK(r.hit && physicsGetUserData(P, r.body) == entity);
    tearDown();
}

// A body standing in for the player surrounds the ray origin. Without the ignore handle
// the ray would stop on the player instead of the cigarette.
TEST(ray_ignores_the_casting_body) {
    setUp();
    PhysBodyDesc d = physicsBodyDescDefault();
    f32 radius = 0.4f;
    f32 halfHeight = 0.5f;
    d.shape = physShapeCapsule(radius, halfHeight);
    d.motion = PHYS_KINEMATIC;
    BodyHandle self = physicsAddBody(P, &d);
    BodyHandle cig = addCigarette(ahead(CIG_DIST), ANY_ENTITY);

    PhysRayRes withIgnore = lookForward(COLLECTOR_REACH, self);
    CHECK(withIgnore.hit && withIgnore.body == cig);

    PhysRayRes without = lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY);
    CHECK(without.hit && without.body == self);
    tearDown();
}

// A dropped ball lands and rests on the floor, with its centre one radius above it.
TEST(dropped_sphere_comes_to_rest_on_floor) {
    setUp();
    addFloor();
    f32 dropHeight = 5.0f;
    f32 settleTime = 3.0f; // seconds, plenty to fall 5 m and stop bouncing
    BodyHandle ball = physicsAddSphere(P, (Vector3){0, dropHeight, 0}, BALL_RADIUS);

    for (int i = 0; i < lroundf(settleTime / PHYS_STEP); ++i) {
        physicsStep(P, PHYS_STEP);
    }

    CHECK_NEAR(physicsGetPosition(P, ball).y, BALL_RADIUS, REST_TOL);
    tearDown();
}

// A very slow frame only simulates PHYS_MAX_FRAME_DT worth of fixed steps.
TEST(fr10_large_frame_spike_is_clamped) {
    setUp();
    f32 slowFrame = 1.0f; // seconds
    physicsStep(P, slowFrame);

    int maxSteps = (int)lroundf(PHYS_MAX_FRAME_DT / PHYS_STEP);
    int steps = physicsGetStepsThisFrame(P);
    CHECK(steps >= maxSteps - 1 && steps <= maxSteps);
    tearDown();
}

// A fast-falling ball must never pass through the floor while every frame is slow.
// Its lowest point has to stay above y = 0.
TEST(fr10_spikes_do_not_tunnel_through_floor) {
    setUp();
    addFloor();
    f32 startHeight = 20.0f;
    f32 fallSpeed = 40.0f; // m/s, about 0.7 m per step, close to the floor's thickness
    f32 slowFrame = 1.0f;  // seconds
    int frames = 20;       // long enough to hit the floor and settle
    BodyHandle ball = physicsAddSphere(P, (Vector3){0, startHeight, 0}, BALL_RADIUS);
    physicsSetVelocity(P, ball, (Vector3){0, -fallSpeed, 0});

    f32 minY = FLT_MAX;
    for (int i = 0; i < frames; ++i) {
        // Alternate between a frame at the cap and one far over it.
        physicsStep(P, i % 2 ? slowFrame : PHYS_MAX_FRAME_DT);
        minY = fminf(minY, physicsGetPosition(P, ball).y);
    }

    CHECK(minY > 0.0f);
    tearDown();
}

// Regression test for D5, fixed in LO4. The step count was never reset, so render
// interpolation treated every frame as a step frame.
TEST(steps_this_frame_resets_when_no_step_runs) {
    setUp();
    physicsStep(P, PHYS_STEP);
    physicsStep(P, PHYS_STEP / 4.0f); // a 240 Hz frame is too short for a step
    CHECK_EQ_INT(physicsGetStepsThisFrame(P), 0);
    tearDown();
}

// The tests below were added after llvm-cov showed these paths were never run, gap G5.

// A collected cigarette is removed from the world, so the ray passes through.
TEST(fr4_removed_cigarette_is_no_longer_hit) {
    setUp();
    BodyHandle cig = addCigarette(ahead(CIG_DIST), ANY_ENTITY);
    CHECK(lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY).hit);

    physicsRemoveBody(P, cig);
    CHECK(!lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY).hit);
    tearDown();
}

// A restart moves the player back to the spawn and stops it, as mapLayoutSpawn does.
TEST(fr6_teleport_places_body_and_clears_motion) {
    setUp();
    Vector3 start = {0, 5, 0};
    Vector3 spawn = {10, 2, -4};
    f32 speed = 3.0f;
    BodyHandle ball = physicsAddSphere(P, start, BALL_RADIUS);
    physicsSetVelocity(P, ball, (Vector3){speed, 0, 0});
    CHECK_NEAR(physicsGetVelocity(P, ball).x, speed, JOLT_TOL);

    physicsTeleport(P, ball, spawn);
    physicsSetVelocity(P, ball, (Vector3){0, 0, 0});

    Vector3 p = physicsGetPosition(P, ball);
    CHECK_NEAR(p.x, spawn.x, JOLT_TOL);
    CHECK_NEAR(p.y, spawn.y, JOLT_TOL);
    CHECK_NEAR(p.z, spawn.z, JOLT_TOL);
    CHECK_NEAR(physicsGetVelocity(P, ball).x, 0, JOLT_TOL);
    tearDown();
}

// Alpha is how far the render is between two fixed steps, so it must stay below 1.
TEST(interpolation_alpha_is_fraction_of_a_step) {
    setUp();
    physicsStep(P, PHYS_STEP * 1.5f); // one step runs, half a step is left over
    CHECK_NEAR(physicsGetAlpha(P), 0.5f, SOLVER_TOL);

    // Uneven frame lengths in steps, from empty to several steps long.
    f32 frameSteps[] = {0.0f, 0.3f, 1.0f, 0.9f, 2.5f, 0.1f, 1.7f, 0.0f, 3.2f, 0.6f};
    for (usize i = 0; i < LEN(frameSteps); ++i) {
        physicsStep(P, frameSteps[i] * PHYS_STEP);
        f32 alpha = physicsGetAlpha(P);
        CHECK(alpha >= 0.0f && alpha < 1.0f);
    }
    tearDown();
}

// A push on a body with no gravity changes its speed by impulse / mass, without
// making it spin.
TEST(impulse_changes_velocity_of_dynamic_body) {
    setUp();
    f32 mass = 2.0f;    // kg
    f32 impulse = 4.0f; // N s
    PhysBodyDesc d = physicsBodyDescDefault();
    d.gravityFactor = 0.0f;
    d.mass = mass;
    BodyHandle b = physicsAddBody(P, &d);

    physicsAddImpulse(P, b, (Vector3){impulse, 0, 0});

    CHECK_NEAR(physicsGetVelocity(P, b).x, impulse / mass, SOLVER_TOL);
    Quaternion q = physicsGetRotation(P, b);
    CHECK_NEAR(q.w, 1.0f, JOLT_TOL); // w = 1 means no rotation
    tearDown();
}

// The tests below were added later to cover the last easy paths and reach the 70%
// coverage target for physics.c.

// The game passes PHYS_INVALID_BODY for an entity that has no body. Every call must
// then do nothing and return a safe default instead of touching Jolt.
TEST(invalid_handle_is_safe) {
    setUp();
    BodyHandle none = PHYS_INVALID_BODY;
    Vector3 anyVector = {1, 2, 3};

    physicsSetVelocity(P, none, anyVector);
    physicsAddImpulse(P, none, anyVector);
    physicsAddForce(P, none, anyVector);
    physicsTeleport(P, none, anyVector);
    physicsSetBodyEnabled(P, none, false);
    physicsRemoveBody(P, none);

    CHECK(physicsGetUserData(P, none) == 0);
    Vector3 pos = physicsGetPosition(P, none);
    CHECK(pos.x == 0 && pos.y == 0 && pos.z == 0);
    Vector3 vel = physicsGetVelocity(P, none);
    CHECK(vel.x == 0 && vel.y == 0 && vel.z == 0);
    CHECK_NEAR(physicsGetRotation(P, none).w, 1.0f, JOLT_TOL); // no rotation
    tearDown();
}

// Noclip turns the player's body off and on. Rays skip a disabled body, and enabling it
// again brings it back.
TEST(disabled_body_is_skipped_until_enabled_again) {
    setUp();
    BodyHandle cig = addCigarette(ahead(CIG_DIST), ANY_ENTITY);

    physicsSetBodyEnabled(P, cig, false);
    CHECK(!lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY).hit);
    physicsSetBodyEnabled(P, cig, false); // already off, so nothing changes
    CHECK(!lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY).hit);

    physicsSetBodyEnabled(P, cig, true);
    PhysRayRes r = lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY);
    CHECK(r.hit && r.body == cig);
    tearDown();
}

// After the level loads, the game calls physicsOptimize to speed up lookups. Every body
// must still be found afterwards.
TEST(optimize_keeps_bodies_findable) {
    setUp();
    enum { COUNT = 20 };
    for (int i = 0; i < COUNT; ++i) {
        Vector3 aside = {(f32)(i + 1) * 3.0f, 0, 0}; // spread out, away from the ray
        addCigarette(aside, ANY_ENTITY);
    }
    BodyHandle cig = addCigarette(ahead(CIG_DIST), ANY_ENTITY);

    physicsOptimize(P);

    PhysRayRes r = lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY);
    CHECK(r.hit && r.body == cig);
    tearDown();
}

// FR-6. Every restart destroys and recreates the physics world. This soak test repeats
// the same steps 300 times to catch leaks and crashes. It gives no failure probability.
#define RESTART_CYCLES 300

TEST(fr6_physics_survives_repeated_restarts) {
    for (int i = 0; i < RESTART_CYCLES; ++i) {
        setUp();
        CHECK(P != NULL);
        addCigarette(ahead(CIG_DIST), (u64)i);
        CHECK(lookForward(COLLECTOR_REACH, PHYS_INVALID_BODY).hit);
        physicsStep(P, PHYS_STEP);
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
    RUN(invalid_handle_is_safe);
    RUN(disabled_body_is_skipped_until_enabled_again);
    RUN(optimize_keeps_bodies_findable);
    RUN(fr6_physics_survives_repeated_restarts);
    printf("   FR-6 soak test: %d restart cycles\n", RESTART_CYCLES);
    return TEST_SUMMARY();
}
