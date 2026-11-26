#pragma once
#include <stdalign.h>
#include <stddef.h>

#include "types.h"

typedef struct Region Region;
struct Region {
    Region* next;
    usize capacity;
    usize length;
    alignas(max_align_t) u8 data[]; // every allocation starts max-aligned
};

typedef struct {
    Region* begin;
    Region* end;
} Arena;

Arena arena_create();
void* arena_alloc(Arena* arena, usize size_bytes);
// void* arena_append(Arena* arena, void* data, size_t size_bytes);
void arena_free(Arena* arena);
