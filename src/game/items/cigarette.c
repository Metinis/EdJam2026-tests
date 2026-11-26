#include "items/cigarette.h"

#include "raymath.h"
#include "core/camera.h"
#include "core/entity_tag.h"
#include "core/game.h"
#include "core/render.h"
#include "core/util.h"
#include "global.h"
#include <math.h>
#include <raylib.h>

#define CIGARETTE_MODEL_PATH "resources/models/cigarette.glb"

#define CIGARETTE_SCALE      3.0f
#define CIGARETTE_SPIN_SPEED 120.0f
#define CIGARETTE_BOB_SPEED  2.0f
#define CIGARETTE_BOB_HEIGHT 0.08f

#define CIGARETTE_GLOW_SIZE  0.6f
#define CIGARETTE_GLOW_COLOR (Color){80, 255, 120, 255}
#define CIGARETTE_RADIUS     0.5f

ECS_COMPONENT_DECLARE(CigaretteComp);

static struct {
    bool loaded;
    Model model;
    Vector3 center;
    f32 tipX;
    Texture2D glow;
} s_assets;

typedef struct CigarettePayload {
    Vector3 position;
    f32 phase;
    Camera3D cam;
} CigarettePayload;

void cigaretteLoadAssets(Shader lightShader) {
    s_assets.glow = loadRadialGlowTexture(64, BLANK);

    s_assets.model = LoadModel(CIGARETTE_MODEL_PATH);
    if (s_assets.model.meshCount == 0) {
        TraceLog(LOG_WARNING, "CIGARETTE: failed to load %s", CIGARETTE_MODEL_PATH);
        return;
    }
    modelSetShader(&s_assets.model, lightShader);
    BoundingBox bb = GetModelBoundingBox(s_assets.model);
    s_assets.center = Vector3Scale(Vector3Add(bb.min, bb.max), 0.5f); // pivot is at the filter end
    s_assets.tipX = bb.min.x - s_assets.center.x;
    s_assets.loaded = true;
}

void cigaretteUnloadAssets(void) {
    if (s_assets.loaded) {
        UnloadModel(s_assets.model);
    }
    if (s_assets.glow.id != 0) {
        UnloadTexture(s_assets.glow);
    }
    s_assets = (typeof(s_assets)){0};
}

ecs_entity_t spawnCigarette(ecs_world_t* world, Vector3 position) {
    ecs_entity_t e = ecs_new(world);

    Game* game = &g_Ctx.game;

    PhysBodyDesc d = physicsBodyDescDefault();
    d.motion = PHYS_STATIC;
    // d.mass = 80.0f; // fat fuck
    d.shape = (PhysShape){.type = PHYS_SHAPE_SPHERE, .sphere = {.radius = CIGARETTE_RADIUS}};
    d.position = position;
    // d.allowedDofs = PHYS_DOF_NONE;
    d.smoothEdges = true;
    d.userData = e;
    d.isSensor = true;
    BodyHandle h = physicsAddBody(game->physics, &d);

    PhysicsComp physComp = {.body = h};
    ecs_set_ptr(world, e, PhysicsComp, &physComp);
    ecs_set(world, e, CigaretteComp, {.placeholder = 0});
    ecs_set(world, e, EntityTagComp, {ENTITY_CIGARETTE});
    TransformComp t = transformAt(position);
    ecs_set_ptr(world, e, TransformComp, &t);

    return e;
}

static void drawCigaretteCb(const void* data) {
    const CigarettePayload* cig = (const CigarettePayload*)data;

    f32 t = (f32)GetTime();
    Vector3 pos = cig->position;
    pos.y += sinf(t * CIGARETTE_BOB_SPEED + cig->phase) * CIGARETTE_BOB_HEIGHT;

    if (s_assets.loaded) {
        Matrix centered =
            MatrixTranslate(-s_assets.center.x, -s_assets.center.y, -s_assets.center.z);
        s_assets.model.transform =
            MatrixMultiply(centered, MatrixRotateY(t * CIGARETTE_SPIN_SPEED * DEG2RAD));
        DrawModel(s_assets.model, pos, CIGARETTE_SCALE, WHITE);
    } else {
        DrawCubeV(pos, (Vector3){0.25f, 0.05f, 0.05f}, WHITE);
    }

    if (s_assets.glow.id != 0) {
        f32 pulse = 1.0f + 0.1f * sinf(t * 3.0f + cig->phase);
        drawBlendedBillboard(cig->cam, s_assets.glow, pos, CIGARETTE_GLOW_SIZE * pulse,
                             CIGARETTE_GLOW_COLOR, BLEND_ADDITIVE);
    }
}

void cigaretteSystem(ecs_iter_t* it) {
    TransformComp* transform = ecs_field(it, TransformComp, 1);
    const CameraComp* cam = ecs_get(it->world, g_Ctx.game.playerEntity, CameraComp);
    if (!cam) {
        return;
    }

    for (int i = 0; i < it->count; ++i) {
        CigarettePayload payload = {
            .position = transform[i].position,
            .phase = transform[i].position.x + transform[i].position.z,
            .cam = cam->cam,
        };
        drawPush(PASS_WORLD, drawCigaretteCb, &payload, sizeof(payload));
    }
}

void cigaretteDrawModel(Camera3D cam, Vector3 pos, f32 yawDeg, f32 pitchDeg, f32 scale, f32 ember) {
    if (!s_assets.loaded) {
        return;
    }
    Matrix rot = MatrixMultiply(MatrixRotateZ(pitchDeg * DEG2RAD), MatrixRotateY(yawDeg * DEG2RAD));
    Matrix centered = MatrixTranslate(-s_assets.center.x, -s_assets.center.y, -s_assets.center.z);
    s_assets.model.transform = MatrixMultiply(centered, rot);
    DrawModel(s_assets.model, pos, scale, WHITE);

    if (ember <= 0.0f || s_assets.glow.id == 0) {
        return;
    }
    Vector3 tipLocal = {s_assets.tipX, 0.0f, 0.0f};
    Vector3 tip = Vector3Add(pos, Vector3Scale(Vector3Transform(tipLocal, rot), scale));

    drawBlendedBillboard(cam, s_assets.glow, tip, 0.04f * scale * (0.6f + ember),
                         Fade(ORANGE, ember), BLEND_ADDITIVE);
}

void removeCigarette(ecs_world_t* world, ecs_entity_t e) {
    destroyPhysicsEntity(world, e);
}
