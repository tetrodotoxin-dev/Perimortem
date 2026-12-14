// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_MEMORY_CONTAINER_VECTOR_H
#define PERIMORTEM_MEMORY_CONTAINER_VECTOR_H

#include "perimortem/core/abi/access/vector.h"
#include "perimortem/memory/abi/allocator.h"

// A live record stays at the address supplied to initialize. Growth can replace its allocation. The
// caller retains ownership of the allocator and destroys it after the container.
//
// Resize preserves retained values and initializes new values to zero. Forgetful resize leaves
// contents unspecified. A zero size can produce an empty Access with a null address.
#define PERIMORTEM_DECLARE_VECTOR(type, suffix)                                            \
  typedef struct perimortem_vector_##suffix {                                              \
    alignas(8) U8 storage[56];                                                             \
  } perimortem_vector_##suffix;                                                            \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                           \
  U8 perimortem_vector_##suffix##_initialize(                                              \
      perimortem_vector_##suffix* destination, perimortem_allocator allocator);            \
  C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_vector_##suffix##_destroy(                \
      perimortem_vector_##suffix* vector);                                                 \
  C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)                                  \
      perimortem_vector_##suffix##_get_capacity(const perimortem_vector_##suffix* vector); \
  C_LINKAGE EXPORTED(PERIMORTEM) perimortem_view_vector_##suffix                           \
      perimortem_vector_##suffix##_get_view(const perimortem_vector_##suffix* vector);     \
  C_LINKAGE EXPORTED(PERIMORTEM) perimortem_access_vector_##suffix                         \
      perimortem_vector_##suffix##_get_access(perimortem_vector_##suffix* vector);         \
  C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_vector_##suffix##_resize(                 \
      perimortem_vector_##suffix* vector, ABI_CONTRACT(Count, U64) size);                  \
  C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_vector_##suffix##_forgetful_resize(       \
      perimortem_vector_##suffix* vector, ABI_CONTRACT(Count, U64) size);                  \
  C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_vector_##suffix##_insert(                 \
      perimortem_vector_##suffix* vector, type value);                                     \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                           \
  U8 perimortem_vector_##suffix##_remove_stable(                                           \
      perimortem_vector_##suffix* vector, ABI_CONTRACT(Count, U64) index);                 \
  C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_vector_##suffix##_clear(                  \
      perimortem_vector_##suffix* vector);                                                 \
  C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_vector_##suffix##_reset(                  \
      perimortem_vector_##suffix* vector);

PERIMORTEM_DECLARE_VECTOR(U8, u8)
PERIMORTEM_DECLARE_VECTOR(U16, u16)
PERIMORTEM_DECLARE_VECTOR(U32, u32)
PERIMORTEM_DECLARE_VECTOR(U64, u64)
PERIMORTEM_DECLARE_VECTOR(S8, s8)
PERIMORTEM_DECLARE_VECTOR(S16, s16)
PERIMORTEM_DECLARE_VECTOR(S32, s32)
PERIMORTEM_DECLARE_VECTOR(S64, s64)
PERIMORTEM_DECLARE_VECTOR(R32, r32)
PERIMORTEM_DECLARE_VECTOR(R64, r64)
PERIMORTEM_DECLARE_VECTOR(ABI_CONTRACT(Count, U64), count)
PERIMORTEM_DECLARE_VECTOR(void*, handle)

#undef PERIMORTEM_DECLARE_VECTOR

#endif
