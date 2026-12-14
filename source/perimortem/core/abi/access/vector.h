// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_ACCESS_VECTOR_H
#define PERIMORTEM_CORE_ACCESS_VECTOR_H

#include "perimortem/core/abi/view/vector.h"

// A Vector Access gives writable access to contiguous values. Size counts elements. An empty Access
// has a nonnull pointer and zero size. A null pointer marks an absent optional Access. Creation
// returns a zero size for a null pointer. The other operations require a present Access.
//
// Indexing returns the element address or null outside the range. Slicing clamps the requested
// size. A start outside the range returns an empty Access with the original address.
#define PERIMORTEM_DECLARE_ACCESS_VECTOR(type, record, view_record)                         \
  typedef struct record {                                                                   \
    type* data;                                                                             \
    ABI_CONTRACT(Count, U64) size;                                                          \
  } record;                                                                                 \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  record record##_create(type* data, ABI_CONTRACT(Count, U64) size);                        \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  type* record##_get_data(record access);                                                   \
  C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64) record##_get_size(record access); \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  U8 record##_is_empty(record access);                                                      \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  type* record##_get(record access, ABI_CONTRACT(Count, U64) index);                        \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  record record##_slice(                                                                    \
      record access, ABI_CONTRACT(Count, U64) start, ABI_CONTRACT(Count, U64) size);        \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  view_record record##_get_view(record access);

PERIMORTEM_DECLARE_ACCESS_VECTOR(U8, perimortem_access_vector_u8, perimortem_view_vector_u8)
PERIMORTEM_DECLARE_ACCESS_VECTOR(U16, perimortem_access_vector_u16, perimortem_view_vector_u16)
PERIMORTEM_DECLARE_ACCESS_VECTOR(U32, perimortem_access_vector_u32, perimortem_view_vector_u32)
PERIMORTEM_DECLARE_ACCESS_VECTOR(U64, perimortem_access_vector_u64, perimortem_view_vector_u64)
PERIMORTEM_DECLARE_ACCESS_VECTOR(S8, perimortem_access_vector_s8, perimortem_view_vector_s8)
PERIMORTEM_DECLARE_ACCESS_VECTOR(S16, perimortem_access_vector_s16, perimortem_view_vector_s16)
PERIMORTEM_DECLARE_ACCESS_VECTOR(S32, perimortem_access_vector_s32, perimortem_view_vector_s32)
PERIMORTEM_DECLARE_ACCESS_VECTOR(S64, perimortem_access_vector_s64, perimortem_view_vector_s64)
PERIMORTEM_DECLARE_ACCESS_VECTOR(R32, perimortem_access_vector_r32, perimortem_view_vector_r32)
PERIMORTEM_DECLARE_ACCESS_VECTOR(R64, perimortem_access_vector_r64, perimortem_view_vector_r64)
PERIMORTEM_DECLARE_ACCESS_VECTOR(
    ABI_CONTRACT(Count, U64),
    perimortem_access_vector_count,
    perimortem_view_vector_count)

PERIMORTEM_DECLARE_ACCESS_VECTOR(
    void*,
    perimortem_access_vector_handle,
    perimortem_view_vector_handle)

#undef PERIMORTEM_DECLARE_ACCESS_VECTOR

#endif
