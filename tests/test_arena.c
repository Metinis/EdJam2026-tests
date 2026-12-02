// Unit tests for src/memory/arena.c, requirement FR-9.
#include "memory/arena.h"
#include "test.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define SMALL  100  // bytes, far less than one region
#define MARK   0x5A // any byte value, written and then checked again
#define MARK_2 0x22 // a second, different value

static int countRegions(const Arena* a) {
    int regions = 0;
    for (Region* r = a->begin; r; r = r->next) {
        regions++;
    }
    return regions;
}

TEST(alloc_returns_writable_memory) {
    Arena a = arena_create();
    u8* p = arena_alloc(&a, SMALL);
    CHECK(p != NULL);
    memset(p, MARK, SMALL);
    CHECK_EQ_INT(p[SMALL - 1], MARK);
    arena_free(&a);
}

// If the blocks overlapped, filling q would overwrite the end of p.
TEST(allocations_do_not_overlap) {
    Arena a = arena_create();
    u8* p = arena_alloc(&a, SMALL);
    u8* q = arena_alloc(&a, SMALL);
    memset(p, MARK, SMALL);
    memset(q, MARK_2, SMALL);
    CHECK(p + SMALL <= q || q + SMALL <= p);
    CHECK_EQ_INT(p[SMALL - 1], MARK);
    CHECK_EQ_INT(q[0], MARK_2);
    arena_free(&a);
}

// Sizes just under, exactly at, just over and far over one region.
TEST(alloc_at_and_above_region_capacity) {
    usize sizes[] = {INIT_REGION_CAPACITY - 1, INIT_REGION_CAPACITY, INIT_REGION_CAPACITY + 1,
                     10 * INIT_REGION_CAPACITY};
    for (usize i = 0; i < LEN(sizes); ++i) {
        Arena a = arena_create();
        u8* p = arena_alloc(&a, sizes[i]);
        CHECK(p != NULL);
        memset(p, MARK, sizes[i]);
        CHECK_EQ_INT(p[sizes[i] - 1], MARK);
        arena_free(&a);
    }
}

// Each block gets its own fill value, so a mix-up between blocks shows.
TEST(spill_into_new_regions_preserves_data) {
    Arena a = arena_create();
    enum { N = 8, SZ = 3000 }; // two never fit in one region
    u8* ptrs[N];
    for (int i = 0; i < N; ++i) {
        ptrs[i] = arena_alloc(&a, SZ);
        memset(ptrs[i], i + 1, SZ);
    }

    for (int i = 0; i < N; ++i) {
        CHECK_EQ_INT(ptrs[i][0], i + 1);
        CHECK_EQ_INT(ptrs[i][SZ - 1], i + 1);
    }
    CHECK_EQ_INT(countRegions(&a), N);
    arena_free(&a);
}

// Many random sizes, some bigger than a region. The fixed seed gives the same sizes every run.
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

// Added after mutant A1 survived. An exact fit must reuse the current region.
TEST(exact_fit_reuses_current_region) {
    Arena a = arena_create();
    usize last = 96; // the two parts add up to exactly one region
    arena_alloc(&a, INIT_REGION_CAPACITY - last);
    arena_alloc(&a, last);
    CHECK_EQ_INT(countRegions(&a), 1);
    arena_free(&a);
}

TEST(free_resets_arena_and_allows_reuse) {
    Arena a = arena_create();
    arena_alloc(&a, SMALL);
    arena_free(&a);
    CHECK(a.begin == NULL);
    CHECK(a.end == NULL);
    CHECK(arena_alloc(&a, SMALL) != NULL);
    arena_free(&a);
}

TEST(zero_size_alloc_is_safe) {
    Arena a = arena_create();
    CHECK(arena_alloc(&a, 0) != NULL);
    CHECK(arena_alloc(&a, SMALL) != NULL);
    arena_free(&a);
}

// Regression test for D1, fixed in LO4. Odd-sized allocations broke alignment.
// Each odd size would leave the next block misaligned unless the arena rounds up.
TEST(allocations_are_pointer_aligned) {
    Arena a = arena_create();
    usize sizes[] = {1, 3, 7, 13, INIT_REGION_CAPACITY - 1, 1, INIT_REGION_CAPACITY + 1, 2};
    for (usize i = 0; i < LEN(sizes); ++i) {
        void* p = arena_alloc(&a, sizes[i]);
        CHECK((usize)p % _Alignof(max_align_t) == 0);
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
