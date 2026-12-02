#pragma once
#include "flecs.h"
#include "raylib.h"
#include "memory/arena.h"
#include <stdint.h>

typedef struct Physics Physics;
typedef uint32_t BodyHandle;

extern ECS_COMPONENT_DECLARE(PhysicsComp);

typedef struct PhysicsComp {
    BodyHandle body;
} PhysicsComp;

typedef enum PhysMotion : uint8_t {
    PHYS_STATIC,
    PHYS_KINEMATIC,
    PHYS_DYNAMIC,
} PhysMotion;

typedef enum PhysDOF : uint8_t {
    PHYS_DOF_NONE = 0,
    PHYS_DOF_TX = 1 << 0,
    PHYS_DOF_TY = 1 << 1,
    PHYS_DOF_TZ = 1 << 2,
    PHYS_DOF_RX = 1 << 3,
    PHYS_DOF_RY = 1 << 4,
    PHYS_DOF_RZ = 1 << 5,
    PHYS_DOF_TRANSLATION = PHYS_DOF_TX | PHYS_DOF_TY | PHYS_DOF_TZ,
    PHYS_DOF_ALL = 0b111111,
    PHYS_DOF_PLANE2D = PHYS_DOF_TX | PHYS_DOF_TY | PHYS_DOF_RZ,
} PhysDOF;

typedef enum PhysShapeType : uint8_t {
    PHYS_SHAPE_SPHERE,
    PHYS_SHAPE_BOX,
    PHYS_SHAPE_CAPSULE,
} PhysShapeType;

typedef struct PhysShape {
    PhysShapeType type;
    union {
        struct {
            float radius;
        } sphere;
        struct {
            Vector3 halfExtent;
        } box;
        struct {
            float radius;
            float halfHeight;
        } capsule;
    };
} PhysShape;

static inline PhysShape physShapeSphere(float radius) {
    return (PhysShape){.type = PHYS_SHAPE_SPHERE, .sphere = {radius}};
}
static inline PhysShape physShapeBox(Vector3 halfExtent) {
    return (PhysShape){.type = PHYS_SHAPE_BOX, .box = {halfExtent}};
}
static inline PhysShape physShapeCapsule(float radius, float halfHeight) {
    return (PhysShape){.type = PHYS_SHAPE_CAPSULE, .capsule = {radius, halfHeight}};
}

typedef struct PhysBodyDesc {
    PhysShape shape;
    Vector3 position;
    Quaternion rotation;
    Vector3 linearVelocity;
    Vector3 angularVelocity;

    PhysMotion motion;
    PhysDOF allowedDofs;

    bool isSensor;
    bool allowSleeping;
    bool continuous;
    bool smoothEdges;

    float friction;
    float restitution;
    float linearDamping;
    float angularDamping;
    float gravityFactor;
    float mass;

    uint64_t userData;
} PhysBodyDesc;

PhysBodyDesc physicsBodyDescDefault(void);

typedef struct PhysRayRes {
    bool hit;
    Vector3 position;
    Vector3 normal;
    BodyHandle body;
    f32 distance;
} PhysRayRes;

#define PHYS_INVALID_BODY ((BodyHandle)0xFFFFFFFFu)

#define PHYS_STEP         (1.0f / 60.0f) // fixed simulation step (s)
#define PHYS_MAX_FRAME_DT 0.25f          // longest frame simulated; slower frames are cut

Physics* physicsCreate(Arena* arena);
void physicsDestroy(Physics* p);

void physicsStep(Physics* p, float dt);

void physicsOptimize(Physics* p);

BodyHandle physicsAddBody(Physics* p, const PhysBodyDesc* desc);
BodyHandle physicsAddStaticModel(Physics* p, Model model, Vector3 pos, float scale);
void physicsRemoveBody(Physics* p, BodyHandle b);

BodyHandle physicsAddFloor(Physics* p, Vector3 center, Vector3 halfExtent);
BodyHandle physicsAddSphere(Physics* p, Vector3 pos, float radius);

uint64_t physicsGetUserData(Physics* p, BodyHandle b);
Vector3 physicsGetPosition(Physics* p, BodyHandle b);
Quaternion physicsGetRotation(Physics* p, BodyHandle b);
Vector3 physicsGetVelocity(Physics* p, BodyHandle b);
void physicsSetVelocity(Physics* p, BodyHandle b, Vector3 v);
void physicsAddImpulse(Physics* p, BodyHandle b, Vector3 impulse);
void physicsAddForce(Physics* p, BodyHandle b, Vector3 force);
PhysRayRes physicsRaycast(Physics* p, Vector3 origin, Vector3 direction, f32 maxDist,
                          BodyHandle ignore);
void physicsTeleport(Physics* p, BodyHandle b, Vector3 pos);
void physicsSetBodyEnabled(Physics* p, BodyHandle b, bool enabled);
void destroyPhysicsEntity(ecs_world_t* world, ecs_entity_t e);

f32 physicsGetAlpha(const Physics* p);
int physicsGetStepsThisFrame(const Physics* p);

void physicsStepSystem(ecs_iter_t* it);
void updatePhysicsECS(ecs_iter_t* it);