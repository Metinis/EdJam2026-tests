#include "arena.h"
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define INIT_REGION_CAPACITY 1024 * 4
#define MAX(x, y)            ((x > y) ? x : y)

static Region* region_create(usize size_bytes) {
    Region* region = malloc(sizeof(Region) + size_bytes);
    region->next = NULL;
    region->length = 0;
    region->capacity = size_bytes;
    return region;
}

Arena arena_create() {
    Arena arena;
    arena.begin = NULL;
    arena.end = NULL;
    return arena;
}

void* arena_alloc(Arena* arena, usize size_bytes) {
    if (!arena->begin) {
        assert(!arena->end);
        arena->end = region_create(MAX(INIT_REGION_CAPACITY, size_bytes));
        arena->begin = arena->end;
    }
    // need to find next region with enough bytes, or allocate new
    Region* prev = NULL;
    while (arena->end && arena->end->capacity - arena->end->length < size_bytes) {
        prev = arena->end;
        arena->end = arena->end->next;
    }

    // if arena->end is null, create a new region of needed size
    if (!arena->end) {
        arena->end = region_create(MAX(INIT_REGION_CAPACITY, size_bytes));
        if (prev) {
            prev->next = arena->end;
        }
    }
    void* ret = &arena->end->data[arena->end->length];
    arena->end->length += size_bytes;
    return ret;
}

void arena_free(Arena* arena) {
    Region* curr = arena->begin;
    while (curr) {
        Region* next = curr->next;
        free(curr);
        curr = next;
    }
    arena->begin = NULL;
    arena->end = NULL;
}
