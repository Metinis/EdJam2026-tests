// Static data checks on src/game/core/map_spawns.c  (requirement FR-8)
// Guards level edits: the "Copy entity locations" debug tool regenerates this
// table, so a bad paste is caught here rather than in a play-through.
#include "core/map_spawns.h"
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
    for (size_t i = 0; i < n; ++i) {
        CHECK(s[i].kind >= 0 && s[i].kind < ENTITY_KIND_COUNT);
        CHECK(isfinite(s[i].pos.x) && isfinite(s[i].pos.y) && isfinite(s[i].pos.z));
    }
}
// Pickups must not overlap: two cigarettes closer than the pickup radius (0.5 m,
// items/cigarette.c) would be collected by one interaction.
TEST(cigarettes_do_not_overlap) {
    size_t n;
    const MapSpawn* s = mapSpawns(&n);
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = i + 1; j < n; ++j) {
            if (s[i].kind != ENTITY_CIGARETTE || s[j].kind != ENTITY_CIGARETTE) continue;
            float dx = s[i].pos.x - s[j].pos.x, dy = s[i].pos.y - s[j].pos.y,
                  dz = s[i].pos.z - s[j].pos.z;
            CHECK(dx * dx + dy * dy + dz * dz > 1.0f * 1.0f);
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
