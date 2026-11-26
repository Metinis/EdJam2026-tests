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
    size_t spawnCount;
    const MapSpawn* spawns = mapSpawns(&spawnCount);
    for (size_t i = 0; i < spawnCount; ++i) {
        const MapSpawn* s = &spawns[i];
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
