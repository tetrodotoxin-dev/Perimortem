// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_MEMORY_ALLOCATOR_ARENA_H
#define PERIMORTEM_MEMORY_ALLOCATOR_ARENA_H

#include "perimortem/core/abi/access/bytes.h"

// Arena allocates storage that can be reclaimed together. Use and destroy it on the thread that
// created it. Release any resources held by stored values before resetting or destroying it.
typedef struct perimortem_arena perimortem_arena;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_arena* perimortem_arena_create(void);

// Allocates uninitialized bytes aligned to eight bytes. A zero size returns a present empty Access.
// A null Arena returns an absent Access. The allocator treats exhaustion or requests beyond its
// supported size as fatal.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_access_bytes perimortem_arena_allocate(
    perimortem_arena* arena,
    ABI_CONTRACT(Count, U64) size);

// Invalidates earlier allocations and retains the first page for reuse. Passing null does nothing.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_arena_reset(perimortem_arena* arena);

// Releases the Arena and its pages. Passing null does nothing.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_arena_destroy(perimortem_arena* arena);

#endif
