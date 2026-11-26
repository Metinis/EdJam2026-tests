// Unit tests for src/memory/arena.c  (requirement FR-9, docs/LO1-requirements.md)
#include "memory/arena.h"
#include "test.h"
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define REGION_CAP 4096 // INIT_REGION_CAPACITY in arena.c

TEST(alloc_returns_writable_memory) {
    Arena a = arena_create();
    u8* p = arena_alloc(&a, 16);
    CHECK(p != NULL);
    memset(p, 0xAB, 16);
    CHECK_EQ_INT(p[15], 0xAB);
    arena_free(&a);
}

TEST(allocations_do_not_overlap) {
    Arena a = arena_create();
    u8* p = arena_alloc(&a, 100);
    u8* q = arena_alloc(&a, 100);
    memset(p, 0x11, 100);
    memset(q, 0x22, 100);
    CHECK(p + 100 <= q || q + 100 <= p);
    CHECK_EQ_INT(p[99], 0x11);
    CHECK_EQ_INT(q[0], 0x22);
    arena_free(&a);
}

// Boundary values around the region capacity: exactly full, one over, much larger.
TEST(alloc_at_and_above_region_capacity) {
    usize sizes[] = {REGION_CAP - 1, REGION_CAP, REGION_CAP + 1, 10 * REGION_CAP};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        Arena a = arena_create();
        u8* p = arena_alloc(&a, sizes[i]);
        CHECK(p != NULL);
        memset(p, 0x5A, sizes[i]);
        CHECK_EQ_INT(p[sizes[i] - 1], 0x5A);
        arena_free(&a);
    }
}

// Allocations that cannot share a region must chain new regions without
// corrupting earlier data.
TEST(spill_into_new_regions_preserves_data) {
    Arena a = arena_create();
    enum { N = 8, SZ = 3000 }; // 3000 + 3000 > 4096 -> every alloc needs a new region
    u8* ptrs[N];
    for (int i = 0; i < N; ++i) {
        ptrs[i] = arena_alloc(&a, SZ);
        memset(ptrs[i], i + 1, SZ);
    }
    for (int i = 0; i < N; ++i) {
        CHECK_EQ_INT(ptrs[i][0], i + 1);
        CHECK_EQ_INT(ptrs[i][SZ - 1], i + 1);
    }
    int regions = 0;
    for (Region* r = a.begin; r; r = r->next) regions++;
    CHECK_EQ_INT(regions, N);
    arena_free(&a);
}

// Randomised sizes (fixed seed => reproducible): every block keeps its pattern.
TEST(random_sizes_keep_their_contents) {
    srand(13);
    Arena a = arena_create();
    enum { N = 500 };
    u8* ptrs[N];
    usize sizes[N];
    for (int i = 0; i < N; ++i) {
        sizes[i] = 1 + (usize)(rand() % 6000);
        ptrs[i] = arena_alloc(&a, sizes[i]);
        memset(ptrs[i], (u8)i, sizes[i]);
    }
    for (int i = 0; i < N; ++i) {
        CHECK_EQ_INT(ptrs[i][0], (u8)i);
        CHECK_EQ_INT(ptrs[i][sizes[i] - 1], (u8)i);
    }
    arena_free(&a);
}

// Added after mutation analysis (mutant A1 survived): an allocation that exactly
// fills the remaining space must reuse the current region, not open a new one.
TEST(exact_fit_reuses_current_region) {
    Arena a = arena_create();
    arena_alloc(&a, REGION_CAP - 96);
    arena_alloc(&a, 96); // fills the 4 KB region exactly
    int regions = 0;
    for (Region* r = a.begin; r; r = r->next) regions++;
    CHECK_EQ_INT(regions, 1);
    arena_free(&a);
}

TEST(free_resets_arena_and_allows_reuse) {
    Arena a = arena_create();
    arena_alloc(&a, 64);
    arena_free(&a);
    CHECK(a.begin == NULL);
    CHECK(a.end == NULL);
    CHECK(arena_alloc(&a, 64) != NULL);
    arena_free(&a);
}

TEST(zero_size_alloc_is_safe) {
    Arena a = arena_create();
    CHECK(arena_alloc(&a, 0) != NULL);
    CHECK(arena_alloc(&a, 8) != NULL);
    arena_free(&a);
}

// Regression test for D1 (was XFAIL until LO4): after odd-sized allocations every
// pointer must still be aligned for any type, in every region.
TEST(allocations_are_pointer_aligned) {
    Arena a = arena_create();
    usize sizes[] = {1, 3, 7, 13, 4095, 1, 5000, 2};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        void* p = arena_alloc(&a, sizes[i]);
        CHECK((uintptr_t)p % _Alignof(max_align_t) == 0);
    }
    arena_free(&a);
}

int main(void) {
    printf("== arena ==\n");
    RUN(alloc_returns_writable_memory);
    RUN(allocations_do_not_overlap);
    RUN(alloc_at_and_above_region_capacity);
    RUN(spill_into_new_regions_preserves_data);
    RUN(random_sizes_keep_their_contents);
    RUN(exact_fit_reuses_current_region);
    RUN(free_resets_arena_and_allows_reuse);
    RUN(zero_size_alloc_is_safe);
    RUN(allocations_are_pointer_aligned);
    return TEST_SUMMARY();
}
