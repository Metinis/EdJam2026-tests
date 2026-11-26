// Fault-injection tests for the out-of-memory paths of src/memory/arena.c
// (requirement FR-9, LO4 gap G6). Linked with -Wl,--wrap=malloc, so every
// malloc in arena.c goes through __wrap_malloc below, which can be told to fail
// on the n-th call. These paths cannot be reached any other way in a test.
#include "memory/arena.h"
#include "test.h"
#include <stdlib.h>
#include <string.h>

void* __real_malloc(size_t size);

static int s_failOnCall; // 0 = never fail; n = fail the n-th call from now
static int s_calls;

void* __wrap_malloc(size_t size) {
    if (s_failOnCall && ++s_calls == s_failOnCall) {
        return NULL;
    }
    return __real_malloc(size);
}

static void failNthMalloc(int n) {
    s_failOnCall = n;
    s_calls = 0;
}

TEST(first_region_failure_returns_null_and_leaves_arena_empty) {
    Arena a = arena_create();
    failNthMalloc(1);
    CHECK(arena_alloc(&a, 64) == NULL);
    CHECK(a.begin == NULL);
    CHECK(a.end == NULL);
    failNthMalloc(0);
    CHECK(arena_alloc(&a, 64) != NULL); // recovers once memory is available
    arena_free(&a);
}

TEST(chaining_failure_keeps_earlier_data_and_chain_usable) {
    Arena a = arena_create();
    u8* first = arena_alloc(&a, 3000);
    CHECK(first != NULL);
    memset(first, 0x5A, 3000);

    failNthMalloc(1); // the next region (needed for another 3000 bytes) fails
    CHECK(arena_alloc(&a, 3000) == NULL);
    CHECK(a.begin != NULL && a.end != NULL); // chain not lost
    CHECK_EQ_INT(first[0], 0x5A);
    CHECK_EQ_INT(first[2999], 0x5A);

    failNthMalloc(0);
    u8* second = arena_alloc(&a, 3000); // works again and links correctly
    CHECK(second != NULL);
    int regions = 0;
    for (Region* r = a.begin; r; r = r->next) regions++;
    CHECK_EQ_INT(regions, 2);
    arena_free(&a);
}

TEST(small_allocs_after_failure_reuse_existing_space) {
    Arena a = arena_create();
    CHECK(arena_alloc(&a, 100) != NULL);
    failNthMalloc(1);
    CHECK(arena_alloc(&a, 8000) == NULL); // needs a new oversized region: fails
    CHECK(arena_alloc(&a, 100) != NULL);  // fits in the first region: no malloc
    failNthMalloc(0);
    arena_free(&a);
}

int main(void) {
    printf("== arena out-of-memory (fault injection) ==\n");
    RUN(first_region_failure_returns_null_and_leaves_arena_empty);
    RUN(chaining_failure_keeps_earlier_data_and_chain_usable);
    RUN(small_allocs_after_failure_reuse_existing_space);
    return TEST_SUMMARY();
}
