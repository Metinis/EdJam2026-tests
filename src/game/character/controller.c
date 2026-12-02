#include "character/controller.h"
#include "raymath.h"
#include "core/camera.h"
#include "core/game.h"
#include "global.h"
#include <math.h>

ECS_COMPONENT_DECLARE(ControllerComp);

static Vector3 getWishDir(const CameraComp* cam) {
    Vector3 fwd = Vector3Normalize((Vector3){cam->forward.x, 0.0f, cam->forward.z});
    Vector3 right = Vector3Normalize((Vector3){cam->right.x, 0.0f, cam->right.z});

    Vector3 wish = Vector3Zero();
    if (IsKeyDown(KEY_W)) {
        wish = Vector3Add(wish, fwd);
    }
    if (IsKeyDown(KEY_S)) {
        wish = Vector3Subtract(wish, fwd);
    }
    if (IsKeyDown(KEY_D)) {
        wish = Vector3Add(wish, right);
    }
    if (IsKeyDown(KEY_A)) {
        wish = Vector3Subtract(wish, right);
    }
    if (Vector3LengthSqr(wish) > 0.0f) {
        wish = Vector3Normalize(wish);
    }
    return wish;
}

static bool canStep(bool grounded, Vector3 wishDir) {
    return grounded && Vector3LengthSqr(wishDir) > 0.0f;
}

static bool wantsJump(bool grounded) {
    return grounded && (IsKeyDown(KEY_SPACE) || GetMouseWheelMove() < 0.0f); // scroll down ;)
}

static f32 getGroundRate(const ControllerComp* ctrl, Vector2 current, Vector2 target) {
    bool hasInput = Vector2LengthSqr(target) > 0.0f;
    bool reversing = hasInput && Vector2DotProduct(current, target) < 0.0f;

    if (reversing) {
        return ctrl->accel + ctrl->decel;
    }
    return hasInput ? ctrl->accel : ctrl->decel;
}

static Vector3 applyGroundMovement(const ControllerComp* ctrl, Vector3 vel, Vector3 wishDir,
                                   f32 dt) {
    Vector2 current = {vel.x, vel.z};
    Vector2 target = {wishDir.x * ctrl->speed, wishDir.z * ctrl->speed};

    current = Vector2MoveTowards(current, target, getGroundRate(ctrl, current, target) * dt);

    vel.x = current.x;
    vel.z = current.y;
    return vel;
}

static Vector3 applyAirStrafe(const ControllerComp* ctrl, Vector3 vel, Vector3 wishDir, f32 dt) {
    if (Vector3LengthSqr(wishDir) == 0.0f) {
        return vel;
    }

    f32 speedAlongWish = vel.x * wishDir.x + vel.z * wishDir.z;
    f32 addSpeed = ctrl->airSpeedCap - speedAlongWish;
    if (addSpeed <= 0.0f) {
        return vel;
    }

    f32 accelSpeed = fminf(ctrl->airAccel * ctrl->speed * dt, addSpeed);
    vel.x += wishDir.x * accelSpeed;
    vel.z += wishDir.z * accelSpeed;
    return vel;
}

#define NOCLIP_SPEED_MULT 2.0f
#define NOCLIP_FAST_MULT  3.0f

static Vector3 getNoclipDir(const CameraComp* cam) {
    Vector3 wish = Vector3Zero();
    if (IsKeyDown(KEY_W)) {
        wish = Vector3Add(wish, cam->forward);
    }
    if (IsKeyDown(KEY_S)) {
        wish = Vector3Subtract(wish, cam->forward);
    }
    if (IsKeyDown(KEY_D)) {
        wish = Vector3Add(wish, cam->right);
    }
    if (IsKeyDown(KEY_A)) {
        wish = Vector3Subtract(wish, cam->right);
    }
    if (IsKeyDown(KEY_SPACE)) {
        wish.y += 1.0f;
    }
    if (IsKeyDown(KEY_LEFT_CONTROL)) {
        wish.y -= 1.0f;
    }
    if (Vector3LengthSqr(wish) > 0.0f) {
        wish = Vector3Normalize(wish);
    }
    return wish;
}

static void setNoclip(Physics* physics, BodyHandle body, ControllerComp* ctrl, bool on) {
    ctrl->noclip = on;
    ctrl->grounded = false;
    physicsSetVelocity(physics, body, Vector3Zero());
    physicsSetBodyEnabled(physics, body, !on);
}

void controllerSystem(ecs_iter_t* it) {
    CameraComp* cam = ecs_field(it, CameraComp, 0);
    PhysicsComp* phys = ecs_field(it, PhysicsComp, 1);
    ControllerComp* ctrl = ecs_field(it, ControllerComp, 2);
    Physics* physics = g_Ctx.game.physics;
    f32 dt = it->delta_time;

    for (int i = 0; i < it->count; ++i) {
        BodyHandle body = phys[i].body;
        if (IsKeyPressed(KEY_V)) {
            setNoclip(physics, body, &ctrl[i], !ctrl[i].noclip);
        }
        Vector3 center = physicsGetPosition(physics, body);

        if (ctrl[i].noclip) {
            f32 speed = ctrl[i].speed * NOCLIP_SPEED_MULT;
            if (IsKeyDown(KEY_LEFT_SHIFT)) {
                speed *= NOCLIP_FAST_MULT;
            }
            Vector3 step = Vector3Scale(getNoclipDir(&cam[i]), speed * dt);
            physicsTeleport(physics, body, Vector3Add(center, step));
            continue;
        }

        Vector3 wishDir = getWishDir(&cam[i]);
        Vector3 vel = physicsGetVelocity(physics, body);
        bool wasGrounded = ctrl[i].grounded;
        bool grounded = characterIsGrounded(physics, body, center, &ctrl[i].shape);
        bool jumping = wantsJump(grounded);
        // Walked off a step (not jumped): stick to the stairs below.
        if (!grounded && wasGrounded && vel.y <= 0.0f &&
            characterSnapToGround(physics, body, center, sqrtf(vel.x * vel.x + vel.z * vel.z) * dt,
                                  &ctrl[i].shape)) {
            grounded = true;
            vel.y = 0.0f;
            center = physicsGetPosition(physics, body);
        }
        ctrl[i].grounded = grounded;

        if (grounded && !jumping) {
            vel = applyGroundMovement(&ctrl[i], vel, wishDir, dt);

            if (canStep(grounded, wishDir) &&
                characterTryStepUp(physics, body, center, wishDir, &ctrl[i].shape)) {
                vel.y = 0.0f;
            }
        } else {
            bool straddlingStep = !jumping && vel.y <= 0.0f && Vector3LengthSqr(wishDir) > 0.0f &&
                                  characterHasFootSupport(physics, body, center, &ctrl[i].shape);
            if (straddlingStep) {
                vel = applyGroundMovement(&ctrl[i], vel, wishDir, dt);
                if (characterTryStepUp(physics, body, center, wishDir, &ctrl[i].shape)) {
                    vel.y = 0.0f;
                }
            } else {
                vel = applyAirStrafe(&ctrl[i], vel, wishDir, dt);
            }
        }

        if (jumping) {
            vel.y = ctrl[i].jumpSpeed;
        }

        physicsSetVelocity(physics, body, vel);
    }
}
