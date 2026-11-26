#include "core/map_layout.h"

#include <stdio.h>

#include "raymath.h"

#include "core/physics.h"
#include "core/shadows.h"
#include "enemy/enemy.h"
#include "items/cigarette.h"

#define MAP_MAX_ENTITIES 512
#define MAP_COPY_BUF     (64 * 1024)
#define FOG_DRAG_SPEED    0.0002f
#define MAP_COPIED_SHOW  2.0f

static const MapSpawn SPAWNS[] = {
    { ENTITY_PLAYER, { -9.50f, -9.40f, -40.86f } },
    { ENTITY_ENEMY, { -30.89f, 1.12f, 10.22f } },
    { ENTITY_ENEMY, { -2.39f, -9.50f, -25.49f } },
    { ENTITY_ENEMY, { -4.01f, -9.50f, -29.05f } },
    { ENTITY_ENEMY, { 11.51f, -9.50f, -18.04f } },
    { ENTITY_ENEMY, { 31.53f, -11.31f, 4.85f } },
    { ENTITY_ENEMY, { -20.91f, -9.50f, -5.52f } },
    { ENTITY_ENEMY, { -20.36f, -10.50f, 5.51f } },
    { ENTITY_ENEMY, { -3.63f, -9.50f, 4.59f } },
    { ENTITY_ENEMY, { -15.15f, -9.50f, -10.93f } },
    { ENTITY_ENEMY, { 32.37f, 0.99f, 55.85f } },
    { ENTITY_ENEMY, { 13.47f, 0.99f, 61.53f } },
    { ENTITY_ENEMY, { 4.01f, 0.99f, 62.68f } },
    { ENTITY_ENEMY, { -48.43f, 0.99f, 55.53f } },
    { ENTITY_ENEMY, { -35.84f, 0.99f, 63.95f } },
    { ENTITY_ENEMY, { -60.08f, 0.99f, -10.39f } },
    { ENTITY_ENEMY, { -57.49f, 0.99f, 10.58f } },
    { ENTITY_ENEMY, { -35.44f, 0.99f, -47.06f } },
    { ENTITY_ENEMY, { 60.24f, 0.99f, -54.33f } },
    { ENTITY_ENEMY, { 16.38f, 1.15f, 0.53f } },
    { ENTITY_ENEMY, { -5.23f, 1.15f, -12.59f } },
    { ENTITY_ENEMY, { 56.01f, 0.99f, -39.60f } },
    { ENTITY_ENEMY, { 62.17f, 0.99f, 13.15f } },
    { ENTITY_ENEMY, { -1.92f, 0.99f, 52.85f } },
    { ENTITY_ENEMY, { -18.21f, 1.15f, 2.66f } },
    { ENTITY_ENEMY, { 32.68f, -7.50f, -16.75f } },
    { ENTITY_ENEMY, { 32.03f, -7.50f, -8.43f } },
    { ENTITY_CIGARETTE, { -3.83f, -9.50f, -30.87f } },
    { ENTITY_CIGARETTE, { 29.69f, -7.50f, -17.25f } },
    { ENTITY_CIGARETTE, { -5.09f, -9.50f, 4.22f } },
    { ENTITY_CIGARETTE, { 0.00f, -9.50f, -3.61f } },
    { ENTITY_CIGARETTE, { -24.75f, -9.50f, -10.93f } },
    { ENTITY_CIGARETTE, { -17.66f, -10.50f, 6.09f } },
    { ENTITY_CIGARETTE, { -7.23f, 1.16f, 4.28f } },
    { ENTITY_CIGARETTE, { -34.55f, 0.99f, -20.08f } },
    { ENTITY_CIGARETTE, { 29.26f, 0.99f, -21.78f } },
    { ENTITY_CIGARETTE, { 65.63f, 0.99f, -59.12f } },
    { ENTITY_CIGARETTE, { -40.38f, 0.99f, -58.54f } },
    { ENTITY_CIGARETTE, { 65.60f, 0.99f, 62.76f } },
    { ENTITY_CIGARETTE, { -15.30f, 0.99f, 64.35f } },
    { ENTITY_CIGARETTE, { -67.43f, 0.99f, -60.04f } },
    { ENTITY_CIGARETTE, { 33.27f, 0.99f, -43.69f } },
    { ENTITY_CIGARETTE, { -14.50f, -9.40f, -42.86f } },
};



static struct {
    f32 copiedAt;
    int copiedCount;
} s_map = {.copiedAt = -MAP_COPIED_SHOW};

static void placePlayer(Game* game, Vector3 pos) {
    ecs_world_t* world = game->gameECS.ecsWorld;
    const PhysicsComp* pc = ecs_get(world, game->playerEntity, PhysicsComp);
    if (!pc) {
        return;
    }
    physicsTeleport(game->physics, pc->body, pos);
    physicsSetVelocity(game->physics, pc->body, Vector3Zero());
    TransformComp t = transformAt(pos);
    ecs_set_ptr(world, game->playerEntity, TransformComp, &t);
}

void mapLayoutSpawn(Game* game) {
    ecs_world_t* world = game->gameECS.ecsWorld;
    for (size_t i = 0; i < sizeof SPAWNS / sizeof SPAWNS[0]; ++i) {
        const MapSpawn* s = &SPAWNS[i];
        switch (s->kind) {
        case ENTITY_PLAYER:
            placePlayer(game, s->pos);
            break;
        case ENTITY_ENEMY:
            spawnEnemy(world, s->pos);
            break;
        case ENTITY_CIGARETTE:
            spawnCigarette(world, s->pos);
            break;
        default:
            break;
        }
    }
}

static int collect(ecs_world_t* world, MapSpawn* out, int max) {
    ecs_query_t* q = ecs_query(
        world, {
                   .terms = {{.id = ecs_id(EntityTagComp)}, {.id = ecs_id(TransformComp)}},
               });
    int count = 0;
    ecs_iter_t it = ecs_query_iter(world, q);
    while (ecs_query_next(&it)) {
        const EntityTagComp* tag = ecs_field(&it, EntityTagComp, 0);
        const TransformComp* transform = ecs_field(&it, TransformComp, 1);
        for (int i = 0; i < it.count; ++i) {
            if (count < max) {
                out[count++] = (MapSpawn){tag[i].kind, transform[i].position};
            }
        }
    }
    ecs_query_fini(q);
    return count;
}

void mapLayoutCopyToClipboard(ecs_world_t* world) {
    static MapSpawn spawns[MAP_MAX_ENTITIES];
    static char buf[MAP_COPY_BUF];

    int count = collect(world, spawns, MAP_MAX_ENTITIES);
    size_t len = (size_t)snprintf(buf, sizeof buf, "static const MapSpawn SPAWNS[] = {\n");
    for (int kind = 0; kind < ENTITY_KIND_COUNT; ++kind) {
        for (int i = 0; i < count && len < sizeof buf; ++i) {
            if ((int)spawns[i].kind != kind) {
                continue;
            }
            Vector3 p = spawns[i].pos;
            len += (size_t)snprintf(buf + len, sizeof buf - len,
                                    "    { %s, { %.2ff, %.2ff, %.2ff } },\n",
                                    entityKindEnumName(spawns[i].kind), p.x, p.y, p.z);
        }
    }
    if (len < sizeof buf) {
        snprintf(buf + len, sizeof buf - len, "};\n");
    }

    SetClipboardText(buf);
    TraceLog(LOG_INFO, "MAP: %d entities copied to clipboard:\n%s", count, buf);
    s_map.copiedAt = (f32)GetTime();
    s_map.copiedCount = count;
}

void mapLayoutDebugPanel(Game* game) {
    static MapSpawn spawns[MAP_MAX_ENTITIES];
    DebugUI* ui = &game->mapUI;
    ecs_world_t* world = game->gameECS.ecsWorld;

    int perKind[ENTITY_KIND_COUNT] = {0};
    int count = collect(world, spawns, MAP_MAX_ENTITIES);
    for (int i = 0; i < count; ++i) {
        perKind[spawns[i].kind]++;
    }
    debugUILabel(ui, TextFormat("%s %d   %s %d   %s %d", entityKindLabel(ENTITY_PLAYER),
                                perKind[ENTITY_PLAYER], entityKindLabel(ENTITY_ENEMY),
                                perKind[ENTITY_ENEMY], entityKindLabel(ENTITY_CIGARETTE),
                                perKind[ENTITY_CIGARETTE]));
    debugUILabel(ui, TextFormat("Enemy AI: %s (P)", game->enemyAIOff ? "OFF" : "ON"));
    debugUILabel(ui, TextFormat("Cig timer: %s", game->timerPaused ? "PAUSED" : "RUNNING"));

    if (debugUIButton(ui, "Copy entity locations")) {
        mapLayoutCopyToClipboard(world);
    }
    if (debugUIButton(ui, "Toggle enemy AI")) {
        game->enemyAIOff = !game->enemyAIOff;
    }
    if (debugUIButton(ui, game->timerPaused ? "Resume timer" : "Pause timer")) {
        game->timerPaused = !game->timerPaused;
    }
    debugUILabel(ui, TextFormat("Shadows: %s", shadowsEnabled() ? "ON" : "OFF"));
    if (debugUIButton(ui, "Toggle shadows")) {
        shadowsSetEnabled(!shadowsEnabled());
    }
    if (debugUIButton(ui, shadowsDebug() ? "Hide cascades" : "Show cascades")) {
        shadowsSetDebug(!shadowsDebug());
    }

    debugUILabel(ui, "Fog");
    Vector4 c       = ColorNormalize(game->fogColor);
    bool    changed = debugUIDrag(ui, "density", &game->fogDensity, FOG_DRAG_SPEED);
    changed |= debugUISlider(ui, "red", &c.x, 0.0f, 1.0f);
    changed |= debugUISlider(ui, "green", &c.y, 0.0f, 1.0f);
    changed |= debugUISlider(ui, "blue", &c.z, 0.0f, 1.0f);
    if (changed) {
        game->fogDensity = fmaxf(game->fogDensity, 0.0f);
        game->fogColor   = ColorFromNormalized(c);
        gameApplyFog(game);
    }
    if (debugUIButton(ui, "Copy fog values")) {
        Color fc = game->fogColor;
        const char* text = TextFormat("#define FOG_DENSITY %.4ff\n#define FOG_COLOR   (Color){%d, %d, %d, 255}\n",
                                      game->fogDensity, fc.r, fc.g, fc.b);
        SetClipboardText(text);
        TraceLog(LOG_INFO, "MAP: fog values copied to clipboard:\n%s", text);
    }
    if ((f32)GetTime() - s_map.copiedAt < MAP_COPIED_SHOW) {
        debugUILabel(ui, TextFormat("Copied %d entities", s_map.copiedCount));
    }
}
