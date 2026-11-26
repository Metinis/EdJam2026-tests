#include "core/game.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "character/footsteps.h"
#include "character/health.h"
#include "core/camera.h"
#include "core/ecs.h"
#include "core/map_layout.h"
#include "core/outcome.h"
#include "core/physics.h"
#include "core/profile.h"
#include "core/render.h"
#include "core/shadows.h"
#include "core/ui.h"
#include "core/util.h"
#include "enemy/enemy.h"
#include "global.h"
#include "items/cigarette.h"
#include "player/collector.h"
#include "player/player.h"
#include "player/smoking.h"
#include "player/withdrawal.h"
#include "weapons/pistol.h"
#include "weapons/pistol_anim.h"

#define RLIGHTS_IMPLEMENTATION
#include "rlights.h"

ECS_COMPONENT_DECLARE(TransformComp);

#define INTRO_TEXT "FRIDAY 13TH"
#define INTRO_HOLD 2.5f
#define INTRO_FADE 2.0f

#define DEATH_TEXT "YOU DIED"
#define WIN_TEXT   "YOU WIN"
#define END_FADE   1.0f
#define END_HOLD   2.0f

#define MOON_POSITION (Vector3){50.0f, 100.0f, 30.0f}
#define MOON_COLOR    (Color){70, 85, 130, 255}
#define AMBIENT_COLOR (float[4]){0.6f, 0.65f, 0.9f, 1.0f}

#define AIM_SPAWN_RANGE 100.0f
#define AIM_SPAWN_LIFT  1.0f

#define DEBUG_PANEL_MARGIN_H 0.0093f
#define DEBUG_PANEL_Y_H      0.037f

#define AI_OFF_X_H    0.0185f
#define AI_OFF_Y_H    0.0185f
#define AI_OFF_FONT_H 0.0185f

#define TITLE_FONT_H 0.125f

#define MAX_FRAME_DT 0.1f

#define FOG_OPAQUE_AT 2.5f
#define FOG_MIN_DENSITY 0.001f

typedef struct TitlePayload {
    const char* text;
    f32 alpha;
} TitlePayload;

static void drawTitle(const char* text, f32 alpha) {
    int fontSize = uiFont(TITLE_FONT_H);
    int x = (GetScreenWidth() - MeasureText(text, fontSize)) / 2;
    int y = (GetScreenHeight() - fontSize) / 2;
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, alpha));
    DrawText(text, x, y, fontSize, Fade(RED, alpha));
}

static void drawTitleCb(const void* data) {
    const TitlePayload* t = (const TitlePayload*)data;
    drawTitle(t->text, t->alpha);
}

static void pushTitle(const char* text, f32 alpha) {
    if (alpha > 0.0f) {
        TitlePayload t = {text, alpha};
        drawPush(PASS_HUD, drawTitleCb, &t, sizeof t);
    }
}

#if defined(PLATFORM_WEB)
static int nextPow2(int v) {
    int p = 1;
    while (p < v) p <<= 1;
    return p;
}

// WebGL 1 can't mipmap or repeat non-power-of-two textures (they render blank),
// so scale those up to the next power of two. Nearest keeps the pixel look.
static void makeTexturesPow2(Model* model) {
    enum { MAX_SHARED = 64 };
    unsigned int oldIds[MAX_SHARED];
    Texture2D newTex[MAX_SHARED];
    int converted = 0;

    for (int i = 0; i < model->materialCount; ++i) {
        Texture2D* tex = &model->materials[i].maps[MATERIAL_MAP_ALBEDO].texture;
        if (tex->id == 0 || (tex->width == nextPow2(tex->width) && tex->height == nextPow2(tex->height))) {
            continue;
        }

        int found = -1;  // the same texture can be shared by several materials
        for (int k = 0; k < converted; ++k) {
            if (oldIds[k] == tex->id) found = k;
        }
        if (found >= 0) {
            *tex = newTex[found];
            continue;
        }
        if (converted >= MAX_SHARED) {
            TraceLog(LOG_WARNING, "MAP: too many NPOT textures, leaving the rest as-is");
            break;
        }

        Image img = LoadImageFromTexture(*tex);
        ImageResizeNN(&img, nextPow2(img.width), nextPow2(img.height));
        Texture2D pot = LoadTextureFromImage(img);
        UnloadImage(img);

        oldIds[converted] = tex->id;
        newTex[converted] = pot;
        converted++;
        UnloadTexture(*tex);
        *tex = pot;
    }
}
#endif

static Model loadMapModel() {
    Model city = LoadModel("resources/models/courtyard_opt.glb");
#if defined(PLATFORM_WEB)
    makeTexturesPow2(&city);
#endif
    for (int i = 0; i < city.materialCount; ++i) {
        Texture2D* tex = &city.materials[i].maps[MATERIAL_MAP_ALBEDO].texture;
        if (tex->id != 0) {
            GenTextureMipmaps(tex);
            SetTextureFilter(*tex, TEXTURE_FILTER_TRILINEAR);
        }
    }
    return city;
}

void gameInputSystem(ecs_iter_t* it) {
    (void)it;
    Game* game = &g_Ctx.game;

    UpdateMusicStream(game->music);

    if (IsKeyPressed(KEY_F1)) {
        game->debugUI.open = !game->debugUI.open;
        if (game->debugUI.open) {
            EnableCursor();
            game->mouseLocked = false;
        } else {
            DisableCursor();
            game->mouseLocked = true;
        }
    }
    game->mapUI.open = game->debugUI.open;
    if (IsKeyPressed(KEY_P)) {
        game->enemyAIOff = !game->enemyAIOff;
    }
    if (IsKeyDown(KEY_TAB) && game->mouseLocked) {
        EnableCursor();
        game->mouseLocked = false;
    }
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !game->mouseLocked && !game->debugUI.open) {
        DisableCursor();
        game->mouseLocked = true;
    }
}

void gameLightViewSystem(ecs_iter_t* it) {
    CameraComp* cam = ecs_field(it, CameraComp, 0);
    Shader shader = g_Ctx.game.lightShader;
    for (int i = 0; i < it->count; ++i) {
        SetShaderValue(shader, shader.locs[SHADER_LOC_VECTOR_VIEW], &cam[i].cam.position,
                       SHADER_UNIFORM_VEC3);
    }
}

static void setFogDensity(Shader shader, f32 density) {
    SetShaderValue(shader, GetShaderLocation(shader, "fogDensity"), &density, SHADER_UNIFORM_FLOAT);
}

void setWorldEffects(Shader shader, bool on) {
    setFogDensity(shader, on ? g_Ctx.game.fogDensity : 0.0f);
    shadowsSetViewmodel(!on);
}

static f32 fogDistance(f32 density) {
    return FOG_OPAQUE_AT / fmaxf(density, FOG_MIN_DENSITY);
}

void gameApplyFog(Game* game) {
    setFogDensity(game->lightShader, game->fogDensity);
    Vector4 color = ColorNormalize(game->fogColor);
    SetShaderValue(game->lightShader, GetShaderLocation(game->lightShader, "fogColor"), &color,
                   SHADER_UNIFORM_VEC3);
    renderSetClearColor(game->fogColor);
    shadowsSetMaxDistance(fogDistance(game->fogDensity));
}

static void setupLighting(Game* game) {
#if defined(PLATFORM_WEB)
    Shader shader = LoadShader("resources/shaders/glsl100/lighting.vs",
                               "resources/shaders/glsl100/lighting.fs");
#else
    Shader shader = LoadShader("resources/shaders/lighting.vs", "resources/shaders/lighting.fs");
#endif
    shader.locs[SHADER_LOC_VECTOR_VIEW] = GetShaderLocation(shader, "viewPos");

    int ambientLoc = GetShaderLocation(shader, "ambient");
    SetShaderValue(shader, ambientLoc, AMBIENT_COLOR, SHADER_UNIFORM_VEC4);

    game->sun = CreateLight(LIGHT_DIRECTIONAL, MOON_POSITION, Vector3Zero(), MOON_COLOR, shader);

    modelSetShader(&game->map.model, shader);

    game->lightShader = shader;

    Vector3 moonDir = Vector3Subtract(game->sun.target, game->sun.position);
    shadowsInit(shader, moonDir, fogDistance(game->fogDensity));
    gameApplyFog(game);
}

void gameInit(Game* game) {
    BeginDrawing();
    ClearBackground(BLACK);
    drawTitle(INTRO_TEXT, 1.0f);
    EndDrawing();

    game->arena = arena_create();
    game->map.model = loadMapModel();
    game->fogDensity = FOG_DENSITY;
    game->fogColor   = FOG_COLOR;
    setupLighting(game);

    game->debugUI = debugUICreate(Vector2Zero());
    game->mapUI = debugUICreate(Vector2Zero());

    game->physics = physicsCreate(&game->arena);
    game->map.body =
        physicsAddStaticModel(game->physics, game->map.model, (Vector3){0.0f, 0.0f, 0.0f}, 1.0f);

    physicsOptimize(game->physics);

    ecs_world_t* world = ecs_init();
    game->gameECS.ecsWorld = world;
    ecsRegister(world);

    withdrawalReset();
    game->playerEntity = makePlayerEntity(game);
    mapLayoutSpawn(game);

    PistolComp pistol = pistolInit();
    ecs_set_ptr(world, game->playerEntity, PistolComp, &pistol);
    PistolAnimComp pistolAnim =
        pistolAnimLoad("resources/models/pistolet/scene.gltf", game->lightShader);
    ecs_set_ptr(world, game->playerEntity, PistolAnimComp, &pistolAnim);

    enemyLoadAssets(game->lightShader);

    cigaretteLoadAssets(game->lightShader);
    smokingLoadAssets();

    DisableCursor();
    game->mouseLocked = true;

    game->music = LoadMusicStream("resources/sound/RakanTrack3.mp3");
    SetMusicVolume(game->music, 0.5f);
    PlayMusicStream(game->music);

    game->shot = LoadSound("resources/sound/shoot.wav");
    SetSoundVolume(game->shot, 1.0f);

    game->reload = LoadSound("resources/sound/reload.mp3");
    SetSoundVolume(game->reload, 1.0f);

    Footsteps footsteps = footstepsLoad("resources/sound/footsteps/concrete%d.wav");
    ecs_set_ptr(world, game->playerEntity, Footsteps, &footsteps);
}

static void drawMapCb(const void* data) {
    const Map* map = *(const Map* const*)data;
    DrawModel(map->model, (Vector3){0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
}

static void drawMapShadowCb(const void* data) {
    const Map* map = *(const Map* const*)data;
    shadowsDrawModel(map->model, Vector3Zero(), (Vector3){0.0f, 1.0f, 0.0f}, 0.0f, Vector3One());
}

bool gameIsPlaying(const Game* game) {
    return game->introTimer >= INTRO_HOLD + INTRO_FADE && game->endTimer == 0.0f;
}

static void drawMapPanelCb(const void* data) {
    (void)data;
    Game* game = &g_Ctx.game;
    if (debugUIBegin(&game->mapUI, "Mapping (F1)")) {
        mapLayoutDebugPanel(game);
    }
    debugUIEnd(&game->mapUI);
}

static void drawAIOffCb(const void* data) {
    (void)data;
    DrawText("ENEMY AI OFF (P)", uiPx(AI_OFF_X_H), uiPx(AI_OFF_Y_H), uiFont(AI_OFF_FONT_H), YELLOW);
}

static bool aimPoint(const Game* game, const CameraComp* cam, Vector3* out) {
    ecs_world_t* world = game->gameECS.ecsWorld;
    const TransformComp* tc = ecs_get(world, game->playerEntity, TransformComp);
    const PhysicsComp* pc = ecs_get(world, game->playerEntity, PhysicsComp);
    PhysRayRes hit =
        physicsRaycast(game->physics, tc->position, cam->forward, AIM_SPAWN_RANGE, pc->body);
    if (!hit.hit) {
        return false;
    }
    *out = (Vector3){hit.position.x, hit.position.y + AIM_SPAWN_LIFT, hit.position.z};
    return true;
}

static void gameRestart(Game* game) {
    gameShutdown(game);
    *game = (Game){0};
    gameInit(game);
}

void gameRun(Game* game) {
    if (game->endTimer > END_FADE + END_HOLD) {
        gameRestart(game);
    }

    ecs_world_t* world = game->gameECS.ecsWorld;

    const Map* map = &game->map;
    drawPush(PASS_WORLD, drawMapCb, &map, sizeof map); // opaque first, glow etc draws over it
    drawPush(PASS_SHADOW, drawMapShadowCb, &map, sizeof map);

    // One clamped dt for the ECS systems and the timers below (review finding R5):
    // the first frame includes load time, and a window drag or focus change can
    // stall for ~1 s, which would otherwise drain the cigarette timer in one step.
    f32 dt = fminf(GetFrameTime(), MAX_FRAME_DT);
    ecs_progress(world, dt);

    const CameraComp* cam = ecs_get(world, game->playerEntity, CameraComp);
    Vector3 spawnAt;
    if (IsKeyPressed(KEY_G) && aimPoint(game, cam, &spawnAt)) {
        spawnEnemy(world, spawnAt);
    }
    if (IsKeyPressed(KEY_H) && aimPoint(game, cam, &spawnAt)) {
        spawnCigarette(world, spawnAt);
    }

    game->introTimer += dt;
    f32 panelMargin = (f32)uiPx(DEBUG_PANEL_MARGIN_H);
    f32 panelY = (f32)uiPx(DEBUG_PANEL_Y_H);
    game->debugUI.pos = (Vector2){panelMargin, panelY};
    game->mapUI.pos = (Vector2){(f32)GetScreenWidth() - debugUIWidth() - panelMargin, panelY};
    drawPush(PASS_HUD, drawMapPanelCb, NULL, 0);
    if (game->enemyAIOff) {
        drawPush(PASS_HUD, drawAIOffCb, NULL, 0);
    }
    pushTitle(INTRO_TEXT, 1.0f - Clamp((game->introTimer - INTRO_HOLD) / INTRO_FADE, 0.0f, 1.0f));

    const HealthComp* health = ecs_get(world, game->playerEntity, HealthComp);
    const CollectorComp* collector = ecs_get(world, game->playerEntity, CollectorComp);
    const char* endText = NULL;
    game->outcome = gameOutcomeLatch(game->outcome, health, collector);
    switch (game->outcome) {
    case OUTCOME_DEATH:
        endText = DEATH_TEXT;
        break;
    case OUTCOME_WIN:
        endText = WIN_TEXT;
        break;
    case OUTCOME_NONE:
        break;
    }
    if (endText) {
        game->endTimer += dt;
        pushTitle(endText, Clamp(game->endTimer / END_FADE, 0.0f, 1.0f));
    }

    renderFrame(cam->cam);
    profileFrame(world);
}

void gameShutdown(Game* game) {
    physicsDestroy(game->physics);
    game->physics = NULL;
    arena_free(&game->arena);

    UnloadModel(game->map.model);
    enemyUnloadAssets();
    cigaretteUnloadAssets();
    smokingUnloadAssets();
    shadowsUnload();
    UnloadShader(game->lightShader);
    lightsCount = 0; // rlights static, otherwise each restart eats a light slot
    UnloadMusicStream(game->music);
    UnloadSound(game->shot);
    UnloadSound(game->reload);

    ecs_world_t* world = game->gameECS.ecsWorld;
    footstepsUnload(ecs_get_mut(world, game->playerEntity, Footsteps));
    pistolAnimUnload(ecs_get_mut(world, game->playerEntity, PistolAnimComp));
    ecs_fini(world);
}
