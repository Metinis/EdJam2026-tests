#pragma once
#include "types.h"

typedef struct Region Region;
struct Region {
    Region* next;
    usize capacity;
    usize length;
    u8 data[];
};

typedef struct {
    Region* begin;
    Region* end;
} Arena;

Arena arena_create();
void* arena_alloc(Arena* arena, usize size_bytes);
// void* arena_append(Arena* arena, void* data, size_t size_bytes);
void arena_free(Arena* arena);
