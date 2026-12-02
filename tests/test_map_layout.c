// Checks on the spawn table in src/game/core/map_spawns.c, requirement FR-8.
// The table is pasted from a debug tool, so these catch a bad paste early.
#include "core/map_spawns.h"
#include "items/cigarette.h"
#include "player/collector.h"
#include "test.h"

TEST(exactly_one_player_spawn) {
    CHECK_EQ_INT(mapSpawnCount(ENTITY_PLAYER), 1);
}

TEST(level_is_winnable) {
    CHECK(mapSpawnCount(ENTITY_CIGARETTE) >= CIGARETTES_TO_WIN);
}

TEST(has_enemies) {
    CHECK(mapSpawnCount(ENTITY_ENEMY) > 0);
}

TEST(all_kinds_valid_and_positions_finite) {
    size_t n;
    const MapSpawn* s = mapSpawns(&n);
    CHECK(n > 0);
    for (usize i = 0; i < n; ++i) {
        CHECK(s[i].kind >= 0 && s[i].kind < ENTITY_KIND_COUNT);
        CHECK(isfinite(s[i].pos.x) && isfinite(s[i].pos.y) && isfinite(s[i].pos.z));
    }
}

// Two cigarettes closer than two radii overlap and would be collected together.
TEST(cigarettes_do_not_overlap) {
    size_t n;
    const MapSpawn* s = mapSpawns(&n);
    f32 minDist = 2 * CIGARETTE_RADIUS;
    for (usize i = 0; i < n; ++i) {
        for (usize j = i + 1; j < n; ++j) {
            if (s[i].kind != ENTITY_CIGARETTE || s[j].kind != ENTITY_CIGARETTE) {
                continue;
            }
            f32 dx = s[i].pos.x - s[j].pos.x;
            f32 dy = s[i].pos.y - s[j].pos.y;
            f32 dz = s[i].pos.z - s[j].pos.z;
            CHECK(dx * dx + dy * dy + dz * dz > minDist * minDist);
        }
    }
}

int main(void) {
    printf("== map layout ==\n");
    RUN(exactly_one_player_spawn);
    RUN(level_is_winnable);
    RUN(has_enemies);
    RUN(all_kinds_valid_and_positions_finite);
    RUN(cigarettes_do_not_overlap);
    return TEST_SUMMARY();
}
