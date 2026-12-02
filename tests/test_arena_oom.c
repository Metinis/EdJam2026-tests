// Out-of-memory tests for src/memory/arena.c, requirement FR-9 and gap G6.
// The test is linked with -Wl,--wrap=malloc, so arena.c's malloc calls go through
// __wrap_malloc below, which can be told to make the next call fail.
#include "memory/arena.h"
#include "test.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define SMALL 100  // bytes, fits in a region that already exists
#define MARK  0x5A // written before the failure and checked after it

// Two of these never fit in one region, so the second always needs a new malloc.
enum { BIG = 3000 };

void* __real_malloc(size_t size);

static bool s_failNextMalloc;

void* __wrap_malloc(size_t size) {
    if (s_failNextMalloc) {
        s_failNextMalloc = false;
        return NULL;
    }
    return __real_malloc(size);
}

static void failNextMalloc(void) {
    s_failNextMalloc = true;
}

static int countRegions(const Arena* a) {
    int regions = 0;
    for (Region* r = a->begin; r; r = r->next) {
        regions++;
    }
    return regions;
}

TEST(first_region_failure_returns_null_and_leaves_arena_empty) {
    Arena a = arena_create();
    failNextMalloc();
    CHECK(arena_alloc(&a, SMALL) == NULL);
    CHECK(a.begin == NULL);
    CHECK(a.end == NULL);

    CHECK(arena_alloc(&a, SMALL) != NULL); // malloc works again
    arena_free(&a);
}

TEST(chaining_failure_keeps_earlier_data_and_chain_usable) {
    Arena a = arena_create();
    u8* first = arena_alloc(&a, BIG);
    CHECK(first != NULL);
    memset(first, MARK, BIG);

    failNextMalloc(); // the second region can't be created
    CHECK(arena_alloc(&a, BIG) == NULL);
    CHECK(a.begin != NULL && a.end != NULL); // chain not lost
    CHECK_EQ_INT(first[0], MARK);
    CHECK_EQ_INT(first[BIG - 1], MARK);

    u8* second = arena_alloc(&a, BIG); // malloc works again
    CHECK(second != NULL);
    CHECK_EQ_INT(countRegions(&a), 2);
    arena_free(&a);
}

TEST(small_allocs_after_failure_reuse_existing_space) {
    Arena a = arena_create();
    CHECK(arena_alloc(&a, SMALL) != NULL);

    failNextMalloc();
    CHECK(arena_alloc(&a, 2 * INIT_REGION_CAPACITY) == NULL); // needs a new region, so it fails
    CHECK(arena_alloc(&a, SMALL) != NULL);                    // fits in the first region
    arena_free(&a);
}

int main(void) {
    printf("== arena out-of-memory (fault injection) ==\n");
    RUN(first_region_failure_returns_null_and_leaves_arena_empty);
    RUN(chaining_failure_keeps_earlier_data_and_chain_usable);
    RUN(small_allocs_after_failure_reuse_existing_space);
    return TEST_SUMMARY();
}
