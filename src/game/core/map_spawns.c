#include "core/map_spawns.h"

// Paste the output of the map debug panel's "Copy entity locations" here.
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

const MapSpawn* mapSpawns(size_t* count) {
    *count = sizeof SPAWNS / sizeof SPAWNS[0];
    return SPAWNS;
}

size_t mapSpawnCount(EntityKind kind) {
    size_t n = 0, total;
    const MapSpawn* s = mapSpawns(&total);
    for (size_t i = 0; i < total; ++i) {
        n += s[i].kind == kind;
    }
    return n;
}
