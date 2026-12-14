// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/memory/arena_c.h"

#include "perimortem/memory/abi/allocator/arena.h"
#include "perimortem/memory/abi/container/bytes.h"
#include "perimortem/memory/abi/container/vector.h"

typedef struct test_allocator {
  U8 first[32];
  U8 second[64];
  Count allocations;
  Count releases;
  Count destructions;
  Count growths;
  U8 invalid_release;
} test_allocator;

static U8* allocate_bytes(void* context, Count requested, Count alignment, Count* capacity) {
  test_allocator* state = context;
  if (alignment != 1) {
    return 0;
  }

  ++state->allocations;
  if (requested <= sizeof(state->first)) {
    *capacity = sizeof(state->first);
    return state->first;
  }

  *capacity = sizeof(state->second);
  return state->second;
}

static void release_bytes(void* context, U8* data, Count capacity, Count alignment) {
  test_allocator* state = context;
  if (alignment != 1) {
    state->invalid_release = 1;
  }

  ++state->releases;
  if (state->releases == 1) {
    if (data != state->first || capacity != sizeof(state->first)) {
      state->invalid_release = 1;
    }
  } else if (data != state->second || capacity != sizeof(state->second)) {
    state->invalid_release = 1;
  }
}

static void destroy_allocator(void* context) {
  test_allocator* state = context;
  ++state->destructions;
}

static Count grow_bytes(void* context, Count current, Count required, Count initial) {
  test_allocator* state = context;
  ++state->growths;
  return required > initial ? required : initial;
}

static U32 exercise_allocator(perimortem_allocator allocator) {
  perimortem_bytes bytes;
  const U8 initialized = perimortem_bytes_initialize(&bytes, allocator);
  if (!initialized) {
    return __LINE__;
  }

  const perimortem_option_access_bytes initial = perimortem_bytes_get_access(&bytes);
  const perimortem_resizable_bytes output = perimortem_bytes_get_resizable(&bytes);
  const perimortem_option_access_bytes empty = output.forgetful_resize(output.context, 0);
  const perimortem_option_access_bytes selected = output.resize(output.context, 3);
  if (initial.data || !empty.data || empty.size || !selected.data || selected.size != 3 ||
      selected.data[0] != 0) {
    perimortem_bytes_destroy(&bytes);
    return __LINE__;
  }

  selected.data[0] = 42;

  const perimortem_view_bytes view = perimortem_bytes_get_view(&bytes);
  perimortem_bytes_concat(&bytes, view);

  const perimortem_access_bytes grown = perimortem_bytes_resize(&bytes, 40);
  const Count capacity = perimortem_bytes_get_capacity(&bytes);
  const Count size = perimortem_bytes_get_size(&bytes);
  if (grown.data[0] != 42 || grown.data[3] != 42 || grown.data[39] != 0 || capacity < 40 ||
      size != 40) {
    perimortem_bytes_destroy(&bytes);
    return __LINE__;
  }

  const perimortem_option_access_bytes replaced = output.forgetful_resize(output.context, 40);
  if (!replaced.data || replaced.size != 40) {
    perimortem_bytes_destroy(&bytes);
    return __LINE__;
  }

  perimortem_bytes_clear(&bytes);

  const perimortem_option_access_bytes retained = perimortem_bytes_get_access(&bytes);
  if (retained.data != replaced.data || retained.size != 0) {
    perimortem_bytes_destroy(&bytes);
    return __LINE__;
  }

  perimortem_bytes_reset(&bytes);

  const perimortem_option_access_bytes detached = perimortem_bytes_get_access(&bytes);
  perimortem_bytes_destroy(&bytes);
  return detached.data || detached.size ? __LINE__ : 0;
}

U32 perimortem_validation_bytes(void) {
  test_allocator context = {0};

  perimortem_allocator custom = {
    &context, allocate_bytes, release_bytes, grow_bytes, destroy_allocator};

  const U32 custom_failure = exercise_allocator(custom);
  const Count early_destructions = context.destructions;
  perimortem_allocator_destroy(&custom);
  perimortem_allocator_destroy(&custom);
  perimortem_allocator_destroy(nullptr);
  if (custom_failure) {
    return custom_failure;
  }

  if (context.allocations != 2 || context.releases != 2 || context.invalid_release ||
      early_destructions != 0 || context.destructions != 1 || context.growths != 3) {
    return __LINE__;
  }

  if (custom.context || custom.allocate || custom.release || custom.growth || custom.destroy) {
    return __LINE__;
  }

  perimortem_allocator global = perimortem_allocator_global();
  const U32 global_failure = exercise_allocator(global);
  perimortem_allocator_destroy(&global);
  if (global_failure) {
    return global_failure;
  }

  perimortem_allocator thread = perimortem_allocator_thread();
  const U32 thread_failure = exercise_allocator(thread);
  perimortem_allocator_destroy(&thread);
  if (thread_failure) {
    return thread_failure;
  }

  perimortem_allocator arena = perimortem_allocator_arena();
  const U32 arena_failure = exercise_allocator(arena);
  perimortem_allocator_destroy(&arena);
  return arena_failure;
}

static U32 exercise_alignment(perimortem_allocator allocator) {
  Count capacity = 0;
  U8* data = allocator.allocate(allocator.context, 33, 64, &capacity);
  if (!data) {
    return __LINE__;
  }

  const U8 valid = capacity >= 33 && ((CppSize)data & 63) == 0;
  allocator.release(allocator.context, data, capacity, 64);
  return valid ? 0 : __LINE__;
}

typedef struct vector_allocator {
  alignas(4) U8 storage[11];
  U8 released;
} vector_allocator;

static U8* allocate_vector(void* context, Count requested, Count alignment, Count* capacity) {
  vector_allocator* state = context;
  if (requested != 8 || alignment != 4) {
    return 0;
  }

  *capacity = sizeof(state->storage);
  return state->storage;
}

static void release_vector(void* context, U8* data, Count capacity, Count alignment) {
  vector_allocator* state = context;
  state->released = data == state->storage && capacity == sizeof(state->storage) && alignment == 4;
}

static Count exact_growth(void* context, Count current, Count required, Count initial) {
  return required;
}

U32 perimortem_validation_vector(void) {
  const perimortem_allocator global = perimortem_allocator_global();
  const perimortem_allocator thread = perimortem_allocator_thread();
  perimortem_allocator arena = perimortem_allocator_arena();
  const U32 global_failure = exercise_alignment(global);
  const U32 thread_failure = exercise_alignment(thread);
  const U32 arena_failure = exercise_alignment(arena);
  perimortem_allocator_destroy(&arena);
  if (global_failure || thread_failure || arena_failure) {
    return __LINE__;
  }

  vector_allocator context = {0};

  const perimortem_allocator custom = {&context, allocate_vector, release_vector, exact_growth, 0};

  perimortem_vector_u32 exact;
  const U8 created = perimortem_vector_u32_initialize(&exact, custom);
  if (!created) {
    return __LINE__;
  }

  perimortem_vector_u32_resize(&exact, 2);

  const Count supplied = perimortem_vector_u32_get_capacity(&exact);
  perimortem_vector_u32_destroy(&exact);
  if (supplied != 2 || !context.released) {
    return __LINE__;
  }

  perimortem_vector_u32 vector;
  const U8 initialized = perimortem_vector_u32_initialize(&vector, thread);
  if (!initialized) {
    return __LINE__;
  }

  perimortem_vector_u32_insert(&vector, 42);
  perimortem_vector_u32_resize(&vector, 80);

  const perimortem_access_vector_u32 values = perimortem_vector_u32_get_access(&vector);
  const Count capacity = perimortem_vector_u32_get_capacity(&vector);
  if (!values.data || values.size != 80 || values.data[0] != 42 || values.data[79] != 0 ||
      capacity < 80) {
    perimortem_vector_u32_destroy(&vector);
    return __LINE__;
  }

  values.data[1] = 19;

  const U8 removed = perimortem_vector_u32_remove_stable(&vector, 0);
  const perimortem_view_vector_u32 retained = perimortem_vector_u32_get_view(&vector);
  if (!removed || retained.size != 79 || retained.data[0] != 19) {
    perimortem_vector_u32_destroy(&vector);
    return __LINE__;
  }

  perimortem_vector_u32_forgetful_resize(&vector, 0);

  const perimortem_access_vector_u32 empty = perimortem_vector_u32_get_access(&vector);
  perimortem_vector_u32_destroy(&vector);
  return empty.data || empty.size ? __LINE__ : 0;
}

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
