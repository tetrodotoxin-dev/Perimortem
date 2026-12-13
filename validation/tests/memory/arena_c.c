// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/memory/arena_c.h"

#include "perimortem/memory/abi/allocator/arena.h"

static U32 exercise(perimortem_arena* arena) {
  const perimortem_option_access_bytes first = perimortem_arena_allocate(arena, 3);
  if (!first.data || first.size != 3) {
    return 1;
  }

  first.data[0] = 42;

  const perimortem_option_access_bytes empty = perimortem_arena_allocate(arena, 0);
  const perimortem_option_access_bytes second = perimortem_arena_allocate(arena, 8);
  if (empty.data != first.data + 8 || empty.size != 0 || second.data != empty.data ||
      second.size != 8) {
    return 2;
  }

  const perimortem_option_access_bytes large = perimortem_arena_allocate(arena, 1 << 16);
  if (!large.data || large.size != (1 << 16) || first.data[0] != 42) {
    return 3;
  }

  perimortem_arena_reset(arena);

  const perimortem_option_access_bytes reused = perimortem_arena_allocate(arena, 3);
  if (!reused.data || reused.size != 3) {
    return 4;
  }

  const perimortem_option_access_bytes missing = perimortem_arena_allocate(nullptr, 3);
  if (missing.data || missing.size != 0) {
    return 5;
  }

  perimortem_arena_reset(nullptr);
  perimortem_arena_destroy(nullptr);
  return 0;
}

U32 perimortem_validation_arena(void) {
  perimortem_arena* arena = perimortem_arena_create();
  const U32 result = exercise(arena);
  perimortem_arena_destroy(arena);
  return result;
}
