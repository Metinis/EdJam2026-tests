#include "core/shadows.h"

#include <math.h>

#include "raymath.h"
#include "rlgl.h"
#include "core/render.h"

#define SHADOW_CASCADES     4
#define SHADOW_NEAR         0.05f
#define SHADOW_MAX_DISTANCE 150.0f
#define SHADOW_SPLIT_LAMBDA 0.75f
#define SHADOW_FIRST_SLOT   12
#define LIGHT_NEAR_VERTICAL 0.99f
#define SHADOW_CASTER_ROOM  50.0f

#if defined(PLATFORM_WEB)
#define SHADOW_RES    1024
#define DEPTH_VS_PATH "resources/shaders/glsl100/depth.vs"
#define DEPTH_FS_PATH "resources/shaders/glsl100/depth.fs"
#else
#define SHADOW_RES    2048
#define DEPTH_VS_PATH "resources/shaders/depth.vs"
#define DEPTH_FS_PATH "resources/shaders/depth.fs"
#endif

static struct {
    bool loaded;
    bool enabled;
    bool debug;
    Shader light;
    Shader depth;
    Vector3 lightDir;
    f32 splits[SHADOW_CASCADES + 1];
    RenderTexture2D maps[SHADOW_CASCADES];
    Matrix vp[SHADOW_CASCADES];
    f32 texelWorld[SHADOW_CASCADES];
    int locVP[SHADOW_CASCADES];
    int locSplits;
    int locViewDir;
    int locTexel;
    int locTexelWorld;
    int locOn;
    int locDebug;
} s_shadow;

static RenderTexture2D loadDepthTarget(int size) {
    RenderTexture2D target = {0};
    target.id = rlLoadFramebuffer();
    target.texture.width = size;
    target.texture.height = size;
    if (target.id == 0) {
        TraceLog(LOG_WARNING, "SHADOWS: could not create framebuffer");
        return target;
    }
    rlEnableFramebuffer(target.id);
    target.depth.id = rlLoadTextureDepth(size, size, false);
    target.depth.width = size;
    target.depth.height = size;
    target.depth.mipmaps = 1;
    rlFramebufferAttach(target.id, target.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D,
                        0);
    rlFramebufferComplete(target.id);
    rlDisableFramebuffer();
    return target;
}

static void computeSplits(f32 far) {
    f32 n = SHADOW_NEAR;
    for (int i = 0; i <= SHADOW_CASCADES; ++i) {
        f32 t = (f32)i / (f32)SHADOW_CASCADES;
        f32 logSp = n * powf(far / n, t);
        f32 linSp = n + (far - n) * t;
        s_shadow.splits[i] = Lerp(linSp, logSp, SHADOW_SPLIT_LAMBDA);
    }
}

static void applySplits(f32 maxDistance) {
    computeSplits(Clamp(maxDistance, SHADOW_NEAR * 2.0f, SHADOW_MAX_DISTANCE));
    SetShaderValue(s_shadow.light, s_shadow.locSplits, &s_shadow.splits[1], SHADER_UNIFORM_VEC4);
}

void shadowsSetMaxDistance(f32 maxDistance) {
    if (s_shadow.loaded) {
        applySplits(maxDistance);
    }
}

void shadowsInit(Shader lightShader, Vector3 lightDir, f32 maxDistance) {
    s_shadow = (typeof(s_shadow)){0};
    s_shadow.light = lightShader;
    s_shadow.lightDir = Vector3Normalize(lightDir);
    s_shadow.enabled = true;
    s_shadow.depth = LoadShader(DEPTH_VS_PATH, DEPTH_FS_PATH);

    for (int i = 0; i < SHADOW_CASCADES; ++i) {
        s_shadow.maps[i] = loadDepthTarget(SHADOW_RES);
        s_shadow.locVP[i] = GetShaderLocation(lightShader, TextFormat("lightVP%d", i));
        int slot = SHADOW_FIRST_SLOT + i;
        SetShaderValue(lightShader, GetShaderLocation(lightShader, TextFormat("shadowMap%d", i)),
                       &slot, SHADER_UNIFORM_INT);
    }
    s_shadow.locSplits = GetShaderLocation(lightShader, "cascadeSplits");
    s_shadow.locViewDir = GetShaderLocation(lightShader, "viewDir");
    s_shadow.locTexel = GetShaderLocation(lightShader, "shadowTexel");
    s_shadow.locTexelWorld = GetShaderLocation(lightShader, "cascadeTexelWorld");
    s_shadow.locOn = GetShaderLocation(lightShader, "shadowsOn");
    s_shadow.locDebug = GetShaderLocation(lightShader, "shadowDebug");

    f32 texel = 1.0f / (f32)SHADOW_RES;
    SetShaderValue(lightShader, s_shadow.locTexel, &texel, SHADER_UNIFORM_FLOAT);
    applySplits(maxDistance);
    TraceLog(LOG_INFO, "SHADOWS: cascade splits %.2f %.2f %.2f %.2f %.2f", s_shadow.splits[0],
             s_shadow.splits[1], s_shadow.splits[2], s_shadow.splits[3], s_shadow.splits[4]);
    s_shadow.loaded = true;
}

void shadowsUnload(void) {
    if (!s_shadow.loaded) {
        return;
    }
    for (int i = 0; i < SHADOW_CASCADES; ++i) {
        if (s_shadow.maps[i].id != 0) {
            rlUnloadFramebuffer(s_shadow.maps[i].id);
        }
    }
    UnloadShader(s_shadow.depth);
    s_shadow = (typeof(s_shadow)){0};
}

static Vector3 lightUp(void) {
    return fabsf(s_shadow.lightDir.y) > LIGHT_NEAR_VERTICAL ? (Vector3){0.0f, 0.0f, 1.0f}
                                                            : (Vector3){0.0f, 1.0f, 0.0f};
}

static f32 sliceRadius(f32 n, f32 f, f32 tanY, f32 aspect) {
    f32 mid = (n + f) * 0.5f;
    f32 farR = sqrtf((f - mid) * (f - mid) + (f * tanY * aspect) * (f * tanY * aspect) +
                     (f * tanY) * (f * tanY));
    f32 nearR = sqrtf((mid - n) * (mid - n) + (n * tanY * aspect) * (n * tanY * aspect) +
                      (n * tanY) * (n * tanY));
    return fmaxf(farR, nearR);
}

static void renderCascade(int i, Camera3D cam, Vector3 fwd) {
    f32 n = s_shadow.splits[i];
    f32 f = s_shadow.splits[i + 1];
    f32 tanY = tanf(cam.fovy * 0.5f * DEG2RAD);
    f32 aspect = (f32)GetScreenWidth() / (f32)fmaxf((f32)GetScreenHeight(), 1.0f);
    f32 r = sliceRadius(n, f, tanY, aspect);
    f32 texel = 2.0f * r / (f32)SHADOW_RES;

    Vector3 up = lightUp();
    Vector3 centre = Vector3Add(cam.position, Vector3Scale(fwd, (n + f) * 0.5f));
    Matrix rot = MatrixLookAt(Vector3Zero(), s_shadow.lightDir, up);
    Vector3 ls = Vector3Transform(centre, rot);
    ls.x = floorf(ls.x / texel) * texel;
    ls.y = floorf(ls.y / texel) * texel;
    centre = Vector3Transform(ls, MatrixInvert(rot));

    f32 depthRange = 2.0f * r + SHADOW_CASTER_ROOM;
    Vector3 eye = Vector3Subtract(centre, Vector3Scale(s_shadow.lightDir, r + SHADOW_CASTER_ROOM));
    Matrix view = MatrixLookAt(eye, centre, up);
    Matrix proj = MatrixOrtho(-r, r, -r, r, 0.0, depthRange);

    BeginTextureMode(s_shadow.maps[i]);
    ClearBackground(WHITE);
    rlDrawRenderBatchActive();
    rlMatrixMode(RL_PROJECTION);
    rlPushMatrix();
    rlLoadIdentity();
    rlOrtho(-r, r, -r, r, 0.0, depthRange);
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloat(view));
    rlEnableDepthTest();
    drawRunPass(PASS_SHADOW);
    EndMode3D();
    EndTextureMode();

    s_shadow.vp[i] = MatrixMultiply(view, proj);
    s_shadow.texelWorld[i] = texel;
}

void shadowsRender(Camera3D cam) {
    if (!s_shadow.loaded) {
        return;
    }
    Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    if (s_shadow.enabled) {
        for (int i = 0; i < SHADOW_CASCADES; ++i) {
            renderCascade(i, cam, fwd);
        }
    }

    Shader sh = s_shadow.light;
    for (int i = 0; i < SHADOW_CASCADES; ++i) {
        SetShaderValueMatrix(sh, s_shadow.locVP[i], s_shadow.vp[i]);
        rlActiveTextureSlot(SHADOW_FIRST_SLOT + i);
        rlEnableTexture(s_shadow.maps[i].depth.id);
    }
    rlActiveTextureSlot(0);
    SetShaderValue(sh, s_shadow.locViewDir, &fwd, SHADER_UNIFORM_VEC3);
    SetShaderValue(sh, s_shadow.locTexelWorld, s_shadow.texelWorld, SHADER_UNIFORM_VEC4);
    shadowsSetViewmodel(false);
    int debug = s_shadow.debug ? 1 : 0;
    SetShaderValue(sh, s_shadow.locDebug, &debug, SHADER_UNIFORM_INT);
}

void shadowsSetViewmodel(bool viewmodel) {
    if (!s_shadow.loaded) {
        return;
    }
    int on = (s_shadow.enabled && !viewmodel) ? 1 : 0;
    SetShaderValue(s_shadow.light, s_shadow.locOn, &on, SHADER_UNIFORM_INT);
}

void shadowsDrawModel(Model model, Vector3 pos, Vector3 axis, f32 angleDeg, Vector3 scale) {
    int count = model.materialCount;
    Shader* saved = MemAlloc((unsigned int)(sizeof(Shader) * (size_t)(count > 0 ? count : 1)));
    for (int i = 0; i < count; ++i) {
        saved[i] = model.materials[i].shader;
        model.materials[i].shader = s_shadow.depth;
    }
    DrawModelEx(model, pos, axis, angleDeg, scale, WHITE);
    for (int i = 0; i < count; ++i) {
        model.materials[i].shader = saved[i];
    }
    MemFree(saved);
}

void shadowsSetEnabled(bool on) {
    s_shadow.enabled = on;
}

bool shadowsEnabled(void) {
    return s_shadow.enabled;
}

void shadowsSetDebug(bool on) {
    s_shadow.debug = on;
}

bool shadowsDebug(void) {
    return s_shadow.debug;
}
