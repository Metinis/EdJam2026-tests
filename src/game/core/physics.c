#include "core/physics.h"

#include <string.h>

#include "raymath.h"
#include "JoltC/JoltC.h"
#include "core/game.h"
#include "global.h"
#include <float.h>

#ifndef JPC_MAX_PHYSICS_BARRIERS
#define JPC_MAX_PHYSICS_BARRIERS 8
#endif

#define PHYS_STEP         (1.0f / 60.0f)
#define PHYS_MAX_FRAME_DT 0.25f
#define PHYS_TEMP_MEM     (10 * 1024 * 1024)
#define PHYS_MAX_BODIES   4096
#define PHYS_MAX_PAIRS    4096
#define PHYS_MAX_CONTACTS 4096

static_assert(PHYS_STATIC == JPC_MOTION_TYPE_STATIC, "PhysMotion mismatch");
static_assert(PHYS_KINEMATIC == JPC_MOTION_TYPE_KINEMATIC, "PhysMotion mismatch");
static_assert(PHYS_DYNAMIC == JPC_MOTION_TYPE_DYNAMIC, "PhysMotion mismatch");
static_assert(PHYS_DOF_TX == JPC_ALLOWED_DOFS_TRANSLATIONX, "PhysDOF mismatch");
static_assert(PHYS_DOF_TY == JPC_ALLOWED_DOFS_TRANSLATIONY, "PhysDOF mismatch");
static_assert(PHYS_DOF_TZ == JPC_ALLOWED_DOFS_TRANSLATIONZ, "PhysDOF mismatch");
static_assert(PHYS_DOF_RX == JPC_ALLOWED_DOFS_ROTATIONX, "PhysDOF mismatch");
static_assert(PHYS_DOF_RY == JPC_ALLOWED_DOFS_ROTATIONY, "PhysDOF mismatch");
static_assert(PHYS_DOF_RZ == JPC_ALLOWED_DOFS_ROTATIONZ, "PhysDOF mismatch");
static_assert(sizeof(JPC_BodyID) == sizeof(BodyHandle), "BodyHandle size mismatch");

ECS_COMPONENT_DECLARE(PhysicsComp);

// ---------------------------------------------------------------------------
// Layers
// ---------------------------------------------------------------------------

enum { LAYER_NON_MOVING = 0, LAYER_MOVING = 1 };
enum { BP_NON_MOVING = 0, BP_MOVING = 1, NUM_BP_LAYERS = 2 };

static unsigned int bpNumLayers([[maybe_unused]] const void* self) {
    return NUM_BP_LAYERS;
}

static JPC_BroadPhaseLayer bpGetLayer([[maybe_unused]] const void* self, JPC_ObjectLayer layer) {
    return layer == LAYER_NON_MOVING ? BP_NON_MOVING : BP_MOVING;
}

static bool objVsBpCollide([[maybe_unused]] const void* self, JPC_ObjectLayer a,
                           JPC_BroadPhaseLayer b) {
    if (a == LAYER_NON_MOVING) {
        return b == BP_MOVING;
    }
    return true;
}

static bool objPairCollide([[maybe_unused]] const void* self, JPC_ObjectLayer a,
                           JPC_ObjectLayer b) {
    if (a == LAYER_NON_MOVING) {
        return b == LAYER_MOVING;
    }
    return true;
}

// State
struct Physics {
    JPC_TempAllocatorImpl* tempAlloc;
    JPC_JobSystemThreadPool* jobSystem;
    JPC_BroadPhaseLayerInterface* bpInterface;
    JPC_ObjectVsBroadPhaseLayerFilter* objVsBpFilter;
    JPC_ObjectLayerPairFilter* objPairFilter;
    JPC_PhysicsSystem* system;
    JPC_BodyInterface* bodies;
    f32 accumulator;

    // Raycast
    JPC_BroadPhaseLayerFilter* rayBPFilter;
    JPC_ObjectLayerFilter* rayOLFilter;
    JPC_BodyFilter* rayBodyFilter;
    BodyHandle rayIgnore;

    // frame
    int stepsThisFrame;
};

// Conversions
static JPC_BodyID toJolt(BodyHandle h) {
    JPC_BodyID id;
    memcpy(&id, &h, sizeof(id));
    return id;
}

static BodyHandle fromJolt(JPC_BodyID id) {
    BodyHandle h;
    memcpy(&h, &id, sizeof(h));
    return h;
}

static JPC_Vec3 toVec3(Vector3 v) {
    return (JPC_Vec3){.x = v.x, .y = v.y, .z = v.z};
}
static JPC_RVec3 toRVec3(Vector3 v) {
    return (JPC_RVec3){.x = v.x, .y = v.y, .z = v.z};
}
static JPC_Quat toQuat(Quaternion q) {
    return (JPC_Quat){.x = q.x, .y = q.y, .z = q.z, .w = q.w};
}
static Vector3 fromVec3(JPC_Vec3 v) {
    return (Vector3){v.x, v.y, v.z};
}
static Vector3 fromRVec3(JPC_RVec3 v) {
    return (Vector3){(f32)v.x, (f32)v.y, (f32)v.z};
}
static Quaternion fromQuat(JPC_Quat q) {
    return (Quaternion){q.x, q.y, q.z, q.w};
}

// Shapes / bodies (internal)
static void logShapeError(const char* what, JPC_String* err) {
    TraceLog(LOG_ERROR, "PHYSICS: %s shape failed: %s", what,
             err ? JPC_String_c_str(err) : "(no message)");
    if (err) {
        JPC_String_delete(err);
    }
}

static JPC_Shape* createShape(const PhysShape* s) {
    JPC_Shape* shape = nullptr;
    JPC_String* err = nullptr;

    switch (s->type) {
    case PHYS_SHAPE_SPHERE: {
        JPC_SphereShapeSettings st;
        JPC_SphereShapeSettings_default(&st);
        st.Radius = s->sphere.radius;
        if (!JPC_SphereShapeSettings_Create(&st, &shape, &err)) {
            logShapeError("sphere", err);
        }
    } break;

    case PHYS_SHAPE_BOX: {
        JPC_BoxShapeSettings st;
        JPC_BoxShapeSettings_default(&st);
        st.HalfExtent = toVec3(s->box.halfExtent);
        if (!JPC_BoxShapeSettings_Create(&st, &shape, &err)) {
            logShapeError("box", err);
        }
    } break;

    case PHYS_SHAPE_CAPSULE: {
        JPC_CapsuleShapeSettings st;
        JPC_CapsuleShapeSettings_default(&st);
        st.Radius = s->capsule.radius;
        st.HalfHeightOfCylinder = s->capsule.halfHeight;
        if (!JPC_CapsuleShapeSettings_Create(&st, &shape, &err)) {
            logShapeError("capsule", err);
        }
    } break;

    default:
        TraceLog(LOG_ERROR, "PHYSICS: unknown shape type %d", (int)s->type);
        break;
    }
    return shape;
}

// Every body goes through here, so all settings live in one place.
static BodyHandle addBodyWithShape(Physics* p, const JPC_Shape* shape, const PhysBodyDesc* d) {
    JPC_BodyCreationSettings s;
    JPC_BodyCreationSettings_default(&s);

    s.Position = toRVec3(d->position);
    s.Rotation = toQuat(d->rotation);
    s.LinearVelocity = toVec3(d->linearVelocity);
    s.AngularVelocity = toVec3(d->angularVelocity);
    s.UserData = d->userData;

    s.MotionType = (JPC_MotionType)d->motion;
    s.ObjectLayer = d->motion == PHYS_STATIC ? LAYER_NON_MOVING : LAYER_MOVING;
    s.AllowedDOFs = (JPC_AllowedDOFs)d->allowedDofs;

    s.IsSensor = d->isSensor;
    s.AllowSleeping = d->allowSleeping;
    s.MotionQuality = d->continuous ? JPC_MOTION_QUALITY_LINEAR_CAST : JPC_MOTION_QUALITY_DISCRETE;
    s.EnhancedInternalEdgeRemoval = d->smoothEdges;

    s.Friction = d->friction;
    s.Restitution = d->restitution;
    s.LinearDamping = d->linearDamping;
    s.AngularDamping = d->angularDamping;
    s.GravityFactor = d->gravityFactor;

    if (d->mass > 0.0f) {
        // let Jolt compute inertia from the shape.
        s.OverrideMassProperties = JPC_OVERRIDE_MASS_PROPS_CALC_INERTIA;
        s.MassPropertiesOverride.Mass = d->mass;
    }

    s.Shape = shape;

    JPC_Activation act =
        d->motion == PHYS_STATIC ? JPC_ACTIVATION_DONT_ACTIVATE : JPC_ACTIVATION_ACTIVATE;
    return fromJolt(JPC_BodyInterface_CreateAndAddBody(p->bodies, &s, act));
}

// ECS
void physicsStepSystem(ecs_iter_t* it) {
    physicsStep(g_Ctx.game.physics, it->delta_time);
}

void updatePhysicsECS(ecs_iter_t* it) {
    PhysicsComp* phys = ecs_field(it, PhysicsComp, 0);
    TransformComp* transform = ecs_field(it, TransformComp, 1);
    Physics* physics = g_Ctx.game.physics;
    bool stepped = physicsGetStepsThisFrame(physics) > 0;
    f32 alpha = physicsGetAlpha(physics);

    for (int i = 0; i < it->count; i++) {
        if (stepped) {
            transform[i].prevPhysPos = transform[i].currPhysPos;
            transform[i].currPhysPos = physicsGetPosition(physics, phys[i].body);
        }
        transform[i].position =
            Vector3Lerp(transform[i].prevPhysPos, transform[i].currPhysPos, alpha);
    }
}

static bool rayBpAccept(const void* self, JPC_BroadPhaseLayer inLayer) {
    return true; // accept everything for now
}

static bool rayOlAccept(const void* self, JPC_ObjectLayer inLayer) {
    return true; // accept everything for now
}

static bool rayBodyAccept(const void* self, JPC_BodyID inBodyID) {
    const Physics* p = self;
    return fromJolt(inBodyID) != p->rayIgnore;
}

static bool rayBodyAcceptLocked([[maybe_unused]] const void* self,
                                [[maybe_unused]] const JPC_Body* body) {
    return true; // already filtered by ID above
}

// Lifetime
Physics* physicsCreate(Arena* arena) {
    Physics* p = arena_alloc(arena, sizeof(Physics));
    if (!p) {
        TraceLog(LOG_ERROR, "PHYSICS: failed to allocate Physics");
        return nullptr;
    }
    *p = (Physics){0};

    JPC_RegisterDefaultAllocator();
    JPC_FactoryInit();
    JPC_RegisterTypes();

    p->tempAlloc = JPC_TempAllocatorImpl_new(PHYS_TEMP_MEM);
#if defined(PLATFORM_WEB)
    // No pthreads in the wasm build: run all physics jobs on the main thread.
    p->jobSystem = JPC_JobSystemThreadPool_new3(JPC_MAX_PHYSICS_JOBS, JPC_MAX_PHYSICS_BARRIERS, 0);
#else
    p->jobSystem = JPC_JobSystemThreadPool_new2(JPC_MAX_PHYSICS_JOBS, JPC_MAX_PHYSICS_BARRIERS);
#endif

    p->bpInterface =
        JPC_BroadPhaseLayerInterface_new(nullptr, (JPC_BroadPhaseLayerInterfaceFns){
                                                      .GetNumBroadPhaseLayers = bpNumLayers,
                                                      .GetBroadPhaseLayer = bpGetLayer,
                                                  });
    p->objVsBpFilter = JPC_ObjectVsBroadPhaseLayerFilter_new(
        nullptr, (JPC_ObjectVsBroadPhaseLayerFilterFns){.ShouldCollide = objVsBpCollide});
    p->objPairFilter = JPC_ObjectLayerPairFilter_new(
        nullptr, (JPC_ObjectLayerPairFilterFns){.ShouldCollide = objPairCollide});

    p->system = JPC_PhysicsSystem_new();
    JPC_PhysicsSystem_Init(p->system, PHYS_MAX_BODIES,
                           0, // body mutexes (0 = auto)
                           PHYS_MAX_PAIRS, PHYS_MAX_CONTACTS, p->bpInterface, p->objVsBpFilter,
                           p->objPairFilter);

    p->bodies = JPC_PhysicsSystem_GetBodyInterface(p->system);
    // Gravity defaults to (0, -9.81, 0).
    p->rayBPFilter = JPC_BroadPhaseLayerFilter_new(
        nullptr, (JPC_BroadPhaseLayerFilterFns){.ShouldCollide = rayBpAccept});

    p->rayOLFilter = JPC_ObjectLayerFilter_new(
        nullptr, (JPC_ObjectLayerFilterFns){.ShouldCollide = rayOlAccept});

    p->rayBodyFilter =
        JPC_BodyFilter_new(p, (JPC_BodyFilterFns){.ShouldCollide = rayBodyAccept,
                                                  .ShouldCollideLocked = rayBodyAcceptLocked});

    p->rayIgnore = PHYS_INVALID_BODY;
    return p;
}

void physicsDestroy(Physics* p) {
    if (!p) {
        return;
    }
    JPC_BodyFilter_delete(p->rayBodyFilter);
    JPC_ObjectLayerFilter_delete(p->rayOLFilter);
    JPC_BroadPhaseLayerFilter_delete(p->rayBPFilter);
    JPC_PhysicsSystem_delete(p->system);
    JPC_ObjectLayerPairFilter_delete(p->objPairFilter);
    JPC_ObjectVsBroadPhaseLayerFilter_delete(p->objVsBpFilter);
    JPC_BroadPhaseLayerInterface_delete(p->bpInterface);
    JPC_JobSystemThreadPool_delete(p->jobSystem);
    JPC_TempAllocatorImpl_delete(p->tempAlloc);
    JPC_UnregisterTypes();
    JPC_FactoryDelete();
    *p = (Physics){0};
}

void physicsStep(Physics* p, f32 dt) {
    p->stepsThisFrame = 0; // per-call count: interpolation relies on it (D5)
    if (dt > PHYS_MAX_FRAME_DT) {
        dt = PHYS_MAX_FRAME_DT; // don't try to catch up after a long hitch
    }
    p->accumulator += dt;
    while (p->accumulator >= PHYS_STEP) {
        JPC_PhysicsSystem_Update(p->system, PHYS_STEP, 1, p->tempAlloc,
                                 (JPC_JobSystem*)p->jobSystem);
        p->accumulator -= PHYS_STEP;
        p->stepsThisFrame++;
    }
}

f32 physicsGetAlpha(const Physics* p) {
    return p->accumulator / PHYS_STEP;
}
int physicsGetStepsThisFrame(const Physics* p) {
    return p->stepsThisFrame;
}

void physicsOptimize(Physics* p) {
    JPC_PhysicsSystem_OptimizeBroadPhase(p->system);
}

// Bodies
PhysBodyDesc physicsBodyDescDefault(void) {
    // Pull defaults from Jolt itself so they always match the engine.
    JPC_BodyCreationSettings s;
    JPC_BodyCreationSettings_default(&s);

    return (PhysBodyDesc){
        .shape = physShapeSphere(0.5f),
        .position = Vector3Zero(),
        .rotation = QuaternionIdentity(),
        .linearVelocity = Vector3Zero(),
        .angularVelocity = Vector3Zero(),
        .motion = PHYS_DYNAMIC,
        .allowedDofs = (PhysDOF)s.AllowedDOFs,
        .isSensor = s.IsSensor,
        .allowSleeping = s.AllowSleeping,
        .continuous = s.MotionQuality == JPC_MOTION_QUALITY_LINEAR_CAST,
        .smoothEdges = s.EnhancedInternalEdgeRemoval,
        .friction = s.Friction,
        .restitution = s.Restitution,
        .linearDamping = s.LinearDamping,
        .angularDamping = s.AngularDamping,
        .gravityFactor = s.GravityFactor,
        .mass = 0.0f,
        .userData = 0,
    };
}

BodyHandle physicsAddBody(Physics* p, const PhysBodyDesc* desc) {
    JPC_Shape* shape = createShape(&desc->shape);
    if (!shape) {
        return PHYS_INVALID_BODY;
    }
    return addBodyWithShape(p, shape, desc);
}

BodyHandle physicsAddFloor(Physics* p, Vector3 center, Vector3 halfExtent) {
    PhysBodyDesc d = physicsBodyDescDefault();
    d.shape = physShapeBox(halfExtent);
    d.position = center;
    d.motion = PHYS_STATIC;
    return physicsAddBody(p, &d);
}

BodyHandle physicsAddSphere(Physics* p, Vector3 pos, f32 radius) {
    PhysBodyDesc d = physicsBodyDescDefault();
    d.shape = physShapeSphere(radius);
    d.position = pos;
    return physicsAddBody(p, &d);
}

// Merges every mesh in the model into one triangle soup and makes a static mesh collider.
BodyHandle physicsAddStaticModel(Physics* p, Model model, Vector3 pos, f32 scale) {
    usize totalVerts = 0;
    usize totalTris = 0;
    for (int m = 0; m < model.meshCount; m++) {
        totalVerts += (usize)model.meshes[m].vertexCount;
        totalTris += (usize)model.meshes[m].triangleCount;
    }
    if (totalVerts == 0 || totalTris == 0) {
        TraceLog(LOG_WARNING, "PHYSICS: model has no triangles");
        return PHYS_INVALID_BODY;
    }

    Arena scratch = arena_create();
    JPC_Float3* verts = arena_alloc(&scratch, sizeof(JPC_Float3) * totalVerts);
    JPC_IndexedTriangle* tris = arena_alloc(&scratch, sizeof(JPC_IndexedTriangle) * totalTris);
    if (!verts || !tris) {
        TraceLog(LOG_ERROR, "PHYSICS: out of memory building mesh collider");
        arena_free(&scratch);
        return PHYS_INVALID_BODY;
    }

    Matrix xform = MatrixMultiply(model.transform, MatrixScale(scale, scale, scale));

    usize vBase = 0;
    usize tOut = 0;
    for (int m = 0; m < model.meshCount; m++) {
        const Mesh* mesh = &model.meshes[m];

        for (int v = 0; v < mesh->vertexCount; v++) {
            Vector3 vp = {
                mesh->vertices[v * 3 + 0],
                mesh->vertices[v * 3 + 1],
                mesh->vertices[v * 3 + 2],
            };
            vp = Vector3Transform(vp, xform);
            verts[vBase + (usize)v] = (JPC_Float3){vp.x, vp.y, vp.z};
        }

        for (int t = 0; t < mesh->triangleCount; t++) {
            u32 a = (u32)(t * 3 + 0);
            u32 b = (u32)(t * 3 + 1);
            u32 c = (u32)(t * 3 + 2);
            if (mesh->indices) {
                a = mesh->indices[a];
                b = mesh->indices[b];
                c = mesh->indices[c];
            }
            tris[tOut++] = (JPC_IndexedTriangle){
                .idx = {(u32)vBase + a, (u32)vBase + b, (u32)vBase + c},
            };
        }
        vBase += (usize)mesh->vertexCount;
    }

    JPC_MeshShapeSettings ms;
    JPC_MeshShapeSettings_default(&ms);
    ms.TriangleVertices = verts;
    ms.TriangleVerticesLen = totalVerts;
    ms.IndexedTriangles = tris;
    ms.IndexedTrianglesLen = tOut;

    JPC_Shape* shape = nullptr;
    JPC_String* err = nullptr;
    bool ok = JPC_MeshShapeSettings_Create(&ms, &shape, &err);

    arena_free(&scratch); // Jolt has built its own copy by now

    if (!ok) {
        logShapeError("mesh", err);
        return PHYS_INVALID_BODY;
    }

    TraceLog(LOG_INFO, "PHYSICS: static model collider: %zu verts, %zu tris", totalVerts, tOut);

    PhysBodyDesc d = physicsBodyDescDefault();
    d.position = pos;
    d.motion = PHYS_STATIC;
    return addBodyWithShape(p, shape, &d);
}

void physicsRemoveBody(Physics* p, BodyHandle b) {
    if (b == PHYS_INVALID_BODY) {
        return;
    }
    JPC_BodyID id = toJolt(b);
    JPC_BodyInterface_RemoveBody(p->bodies, id);
    JPC_BodyInterface_DestroyBody(p->bodies, id);
}

// Queries
uint64_t physicsGetUserData(Physics* p, BodyHandle b) {
    if (b == PHYS_INVALID_BODY) {
        return 0;
    }
    return JPC_BodyInterface_GetUserData(p->bodies, toJolt(b));
}

Vector3 physicsGetPosition(Physics* p, BodyHandle b) {
    if (b == PHYS_INVALID_BODY) {
        return Vector3Zero();
    }
    return fromRVec3(JPC_BodyInterface_GetPosition(p->bodies, toJolt(b)));
}

Quaternion physicsGetRotation(Physics* p, BodyHandle b) {
    if (b == PHYS_INVALID_BODY) {
        return QuaternionIdentity();
    }
    return fromQuat(JPC_BodyInterface_GetRotation(p->bodies, toJolt(b)));
}

Vector3 physicsGetVelocity(Physics* p, BodyHandle b) {
    if (b == PHYS_INVALID_BODY) {
        return Vector3Zero();
    }
    return fromVec3(JPC_BodyInterface_GetLinearVelocity(p->bodies, toJolt(b)));
}

void physicsSetVelocity(Physics* p, BodyHandle b, Vector3 v) {
    if (b == PHYS_INVALID_BODY) {
        return;
    }
    JPC_BodyInterface_SetLinearVelocity(p->bodies, toJolt(b), toVec3(v));
}

void physicsAddImpulse(Physics* p, BodyHandle b, Vector3 impulse) {
    if (b == PHYS_INVALID_BODY) {
        return;
    }
    JPC_BodyInterface_AddImpulse(p->bodies, toJolt(b), toVec3(impulse));
}

void physicsAddForce(Physics* p, BodyHandle b, Vector3 force) {
    if (b == PHYS_INVALID_BODY) {
        return;
    }
    JPC_BodyInterface_AddForce(p->bodies, toJolt(b), toVec3(force));
}

PhysRayRes physicsRaycast(Physics* p, Vector3 origin, Vector3 direction, f32 maxDist,
                          BodyHandle ignore) {
    JPC_RRayCast ray;
    ray.Origin = toVec3(origin);
    ray.Direction = toVec3(Vector3Scale(Vector3Normalize(direction), maxDist));

    p->rayIgnore = ignore;

    JPC_RayCastResult result;
    result.Fraction = 1.0f + FLT_EPSILON;
    JPC_NarrowPhaseQuery_CastRayArgs args;
    args.Ray = ray;
    args.Result = result;
    args.BroadPhaseLayerFilter = p->rayBPFilter;
    args.ObjectLayerFilter = p->rayOLFilter;
    args.BodyFilter = p->rayBodyFilter;
    args.ShapeFilter = nullptr;
    args.Result.BodyID = toJolt(PHYS_INVALID_BODY);

    JPC_NarrowPhaseQuery* query = JPC_PhysicsSystem_GetNarrowPhaseQuery(p->system);
    bool hit = JPC_NarrowPhaseQuery_CastRay(query, &args);

    PhysRayRes res;
    res.hit = false;

    if (!hit) {
        return res;
    }

    f32 frac = args.Result.Fraction;
    res.hit = hit;
    res.body = fromJolt(args.Result.BodyID);
    res.position = Vector3Add(origin, Vector3Scale(fromVec3(ray.Direction), frac));
    res.normal = (Vector3){0.0f, 1.0f, 0.0f};
    res.distance = frac * maxDist;

    JPC_BodyLockInterface* locks = JPC_PhysicsSystem_GetBodyLockInterface(p->system);
    JPC_BodyLockRead* lock = JPC_BodyLockRead_new(locks, args.Result.BodyID);
    if (JPC_BodyLockRead_Succeeded(lock)) {
        JPC_Body* body = JPC_BodyLockRead_GetBody(lock);
        res.normal = fromVec3(JPC_Body_GetWorldSpaceSurfaceNormal(body, args.Result.SubShapeID2,
                                                                  toRVec3(res.position)));
    }
    JPC_BodyLockRead_delete(lock);

    return res;
}

void physicsTeleport(Physics* p, BodyHandle b, Vector3 pos) {
    if (b == PHYS_INVALID_BODY) {
        return;
    }
    JPC_BodyInterface_SetPositionAndRotation(p->bodies, toJolt(b), toRVec3(pos),
                                             toQuat(QuaternionIdentity()), JPC_ACTIVATION_ACTIVATE);
}
void physicsSetBodyEnabled(Physics* p, BodyHandle b, bool enabled) {
    if (b == PHYS_INVALID_BODY) {
        return;
    }
    JPC_BodyID id = toJolt(b);
    bool added = JPC_BodyInterface_IsAdded(p->bodies, id);
    if (enabled && !added) {
        JPC_BodyInterface_AddBody(p->bodies, id, JPC_ACTIVATION_ACTIVATE);
    } else if (!enabled && added) {
        JPC_BodyInterface_RemoveBody(p->bodies, id);
    }
}

void destroyPhysicsEntity(ecs_world_t* world, ecs_entity_t e) {
    const PhysicsComp* pc = ecs_get(world, e, PhysicsComp);
    if (pc) {
        physicsRemoveBody(g_Ctx.game.physics, pc->body);
    }
    ecs_delete(world, e);
}
