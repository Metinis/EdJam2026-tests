#include "enemy/enemy_anim.h"
#include "raymath.h"
#include "character/health.h"
#include "core/game.h"
#include "core/render.h"
#include "core/shadows.h"
#include "core/util.h"
#include "enemy/enemy.h"

#include <math.h>

ECS_COMPONENT_DECLARE(EnemyAnimComp);

#define ENEMY_MODEL_PATH           "resources/models/Creature2/MonsterPSX.glb"
#define ENEMY_ANIM_FPS             60.0f
#define ENEMY_FALLBACK_CLIP_FRAMES 60.0f

static const char* CLIP_NAMES[ENEMY_CLIP_COUNT] = {
    [ENEMY_CLIP_IDLE] = "MonsterPSX_Rig|Idle_Watchful",
    [ENEMY_CLIP_RUN] = "MonsterPSX_Rig|Run_Frantic",
    [ENEMY_CLIP_ATTACK] = "MonsterPSX_Rig|Attack_Lunge",
    [ENEMY_CLIP_SCREAM] = "MonsterPSX_Rig|Scream.lol",
};

static struct {
    bool loaded;
    Model model;
    ModelAnimation* anims;
    int animCount;
    int clips[ENEMY_CLIP_COUNT];
    f32 scale;
    Vector3 offset;
} s_assets;

typedef struct EnemyPayload {
    Vector3 position;
    f32 yaw;
    int anim;
    f32 frame;
    Color tint;
} EnemyPayload;

static int findAnim(const char* name) {
    return findAnimByName(s_assets.anims, s_assets.animCount, name, "ENEMY");
}

static BoundingBox posedBoundingBox(void) {
    int idle = s_assets.clips[ENEMY_CLIP_IDLE];
    if (idle < 0) {
        return GetModelBoundingBox(s_assets.model);
    }
    UpdateModelAnimation(s_assets.model, s_assets.anims[idle], 0.0f);

    Vector3 mn = {INFINITY, INFINITY, INFINITY};
    Vector3 mx = {-INFINITY, -INFINITY, -INFINITY};
    for (int m = 0; m < s_assets.model.meshCount; ++m) {
        const Mesh* mesh = &s_assets.model.meshes[m];
        const float* v = mesh->animVertices ? mesh->animVertices : mesh->vertices;
        if (!v) {
            continue;
        }
        for (int i = 0; i < mesh->vertexCount; ++i) {
            Vector3 p = Vector3Transform((Vector3){v[i * 3], v[i * 3 + 1], v[i * 3 + 2]},
                                         s_assets.model.transform);
            mn = Vector3Min(mn, p);
            mx = Vector3Max(mx, p);
        }
    }
    if (mn.x > mx.x) {
        return GetModelBoundingBox(s_assets.model);
    }
    return (BoundingBox){mn, mx};
}

// clips dont agree on root pos, pin it so switching anims doesnt pop
static void removeRootMotion(void) {
    for (int a = 0; a < s_assets.animCount; ++a) {
        ModelAnimation* anim = &s_assets.anims[a];
        for (int f = 0; f < anim->keyframeCount; ++f) {
            Transform* pose = anim->keyframePoses[f];
            Vector3 delta = {-pose[0].translation.x, 0.0f, -pose[0].translation.z};
            for (int b = 0; b < anim->boneCount; ++b) {
                pose[b].translation = Vector3Add(pose[b].translation, delta);
            }
        }
    }
}

void enemyAnimLoadAssets(Shader lightShader, f32 halfHeight) {
    for (int c = 0; c < ENEMY_CLIP_COUNT; ++c) {
        s_assets.clips[c] = -1;
    }

    s_assets.model = LoadModel(ENEMY_MODEL_PATH);
    if (s_assets.model.meshCount == 0) {
        TraceLog(LOG_WARNING, "ENEMY: failed to load %s, falling back to cubes", ENEMY_MODEL_PATH);
        return;
    }
    s_assets.anims = LoadModelAnimations(ENEMY_MODEL_PATH, &s_assets.animCount);
    removeRootMotion();
    for (int i = 0; i < s_assets.animCount; ++i) {
        TraceLog(LOG_INFO, "ENEMY: anim %d '%s' (%d frames)", i, s_assets.anims[i].name,
                 s_assets.anims[i].keyframeCount);
    }
    modelSetShader(&s_assets.model, lightShader);

    for (int c = 0; c < ENEMY_CLIP_COUNT; ++c) {
        s_assets.clips[c] = findAnim(CLIP_NAMES[c]);
    }
    if (s_assets.clips[ENEMY_CLIP_IDLE] < 0 && s_assets.animCount > 0) {
        s_assets.clips[ENEMY_CLIP_IDLE] = 0;
    }

    BoundingBox bb = posedBoundingBox();
    f32 height = bb.max.y - bb.min.y;
    s_assets.scale = height > 0.0f ? (2.0f * halfHeight) / height : 1.0f;
    s_assets.offset = (Vector3){
        -(bb.min.x + bb.max.x) * 0.5f * s_assets.scale,
        -halfHeight - bb.min.y * s_assets.scale,
        -(bb.min.z + bb.max.z) * 0.5f * s_assets.scale,
    };
    TraceLog(LOG_INFO, "ENEMY: bbox min (%.3f %.3f %.3f) max (%.3f %.3f %.3f) -> scale %.4f",
             bb.min.x, bb.min.y, bb.min.z, bb.max.x, bb.max.y, bb.max.z, s_assets.scale);

    s_assets.loaded = true;
}

void enemyAnimUnloadAssets(void) {
    if (s_assets.loaded) {
        UnloadModelAnimations(s_assets.anims, s_assets.animCount);
        UnloadModel(s_assets.model);
    }
    s_assets = (typeof(s_assets)){0};
}

EnemyAnimComp enemyAnimInit(void) {
    EnemyAnimComp anim = {0};
    enemyAnimPlay(&anim, ENEMY_CLIP_IDLE, true, 1.0f);
    return anim;
}

void enemyAnimPlay(EnemyAnimComp* anim, EnemyClip clip, bool loop, f32 speed) {
    anim->anim = s_assets.loaded ? s_assets.clips[clip] : -1;
    anim->frame = 0.0f;
    anim->looping = loop;
    anim->animSpeed = speed;
    anim->done = false;
}

static f32 clipFrames(const EnemyAnimComp* anim) {
    return anim->anim >= 0 ? (f32)s_assets.anims[anim->anim].keyframeCount
                           : ENEMY_FALLBACK_CLIP_FRAMES;
}

f32 enemyAnimProgress(const EnemyAnimComp* anim) {
    return Clamp(anim->frame / fmaxf(clipFrames(anim) - 1.0f, 1.0f), 0.0f, 1.0f);
}

static bool advanceAnimation(EnemyAnimComp* anim, f32 dt) {
    anim->frame += dt * ENEMY_ANIM_FPS * anim->animSpeed;
    f32 frames = clipFrames(anim);
    if (anim->looping) {
        if (anim->frame >= frames) {
            anim->frame = fmodf(anim->frame, frames);
        }
        return false;
    }
    if (anim->frame >= frames - 1.0f) {
        anim->frame = frames - 1.0f;
        return true;
    }
    return false;
}

static void drawEnemy(const EnemyPayload* enemy, bool shadow) {
    if (!s_assets.loaded) {
        DrawCube(enemy->position, 1.0f, 2.0f, 1.0f, enemy->tint);
        return;
    }
    if (enemy->anim >= 0) {
        UpdateModelAnimation(s_assets.model, s_assets.anims[enemy->anim], enemy->frame);
    }
    Vector3 up = {0.0f, 1.0f, 0.0f};
    Vector3 offset = Vector3RotateByAxisAngle(s_assets.offset, up, enemy->yaw * DEG2RAD);
    Vector3 pos = Vector3Add(enemy->position, offset);
    Vector3 scale = {s_assets.scale, s_assets.scale, s_assets.scale};
    if (shadow) {
        shadowsDrawModel(s_assets.model, pos, up, enemy->yaw, scale);
    } else {
        DrawModelEx(s_assets.model, pos, up, enemy->yaw, scale, enemy->tint);
    }
}

static void drawEnemyCb(const void* data) {
    drawEnemy((const EnemyPayload*)data, false);
}

static void drawEnemyShadowCb(const void* data) {
    drawEnemy((const EnemyPayload*)data, true);
}

void enemyAnimSystem(ecs_iter_t* it) {
    EnemyAnimComp* anim = ecs_field(it, EnemyAnimComp, 0);

    for (int i = 0; i < it->count; ++i) {
        anim[i].done = advanceAnimation(&anim[i], it->delta_time);
    }
}

void enemyRenderSystem(ecs_iter_t* it) {
    EnemyAnimComp* anim = ecs_field(it, EnemyAnimComp, 0);
    EnemyComp* enemy = ecs_field(it, EnemyComp, 1);
    HealthComp* health = ecs_field(it, HealthComp, 2);
    TransformComp* transform = ecs_field(it, TransformComp, 3);

    for (int i = 0; i < it->count; ++i) {
        EnemyPayload ep = {
            .position = transform[i].position,
            .yaw = enemy[i].yaw,
            .anim = anim[i].anim,
            .frame = anim[i].frame,
            .tint = ColorLerp(WHITE, RED, health[i].hurtTimer / health[i].hurtTime),
        };
        drawPush(PASS_WORLD, drawEnemyCb, &ep, sizeof(ep));
        drawPush(PASS_SHADOW, drawEnemyShadowCb, &ep, sizeof(ep));
    }
}
