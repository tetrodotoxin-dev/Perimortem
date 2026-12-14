// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_VIEW_VECTOR_H
#define PERIMORTEM_CORE_VIEW_VECTOR_H

#include "toolchain/toolchain.h"

// A Vector View reads contiguous values of the declared element type. Size counts elements. The
// empty View has a null pointer and zero size. A null pointer with nonzero size represents an
// absent optional View. Pass a present View to each operation other than creation.
//
// Creation returns a null pointer and size one for an absent View. Indexing returns zero outside
// the range. Slicing clamps the requested size to the elements available from start.
#define PERIMORTEM_DECLARE_VIEW_VECTOR(type, record)                                      \
  typedef struct record {                                                                 \
    type const* data;                                                                     \
    ABI_CONTRACT(Count, U64) size;                                                        \
  } record;                                                                               \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                          \
  record record##_create(type const* data, ABI_CONTRACT(Count, U64) size);                \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                          \
  type const* record##_get_data(record view);                                             \
  C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64) record##_get_size(record view); \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                          \
  U8 record##_is_empty(record view);                                                      \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                          \
  type record##_get(record view, ABI_CONTRACT(Count, U64) index);                         \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                          \
  record record##_slice(                                                                  \
      record view, ABI_CONTRACT(Count, U64) start, ABI_CONTRACT(Count, U64) size);        \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                          \
  U8 record##_equal(record left, record right);                                           \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                          \
  U8 record##_not_equal(record left, record right);

PERIMORTEM_DECLARE_VIEW_VECTOR(U8, perimortem_view_vector_u8)
PERIMORTEM_DECLARE_VIEW_VECTOR(U16, perimortem_view_vector_u16)
PERIMORTEM_DECLARE_VIEW_VECTOR(U32, perimortem_view_vector_u32)
PERIMORTEM_DECLARE_VIEW_VECTOR(U64, perimortem_view_vector_u64)
PERIMORTEM_DECLARE_VIEW_VECTOR(S8, perimortem_view_vector_s8)
PERIMORTEM_DECLARE_VIEW_VECTOR(S16, perimortem_view_vector_s16)
PERIMORTEM_DECLARE_VIEW_VECTOR(S32, perimortem_view_vector_s32)
PERIMORTEM_DECLARE_VIEW_VECTOR(S64, perimortem_view_vector_s64)
PERIMORTEM_DECLARE_VIEW_VECTOR(R32, perimortem_view_vector_r32)
PERIMORTEM_DECLARE_VIEW_VECTOR(R64, perimortem_view_vector_r64)
PERIMORTEM_DECLARE_VIEW_VECTOR(ABI_CONTRACT(Count, U64), perimortem_view_vector_count)

// A Handle View reads a vector of object addresses. The provider establishes the type and lifetime
// of each object. Equality compares addresses.
PERIMORTEM_DECLARE_VIEW_VECTOR(void*, perimortem_view_vector_handle)

#undef PERIMORTEM_DECLARE_VIEW_VECTOR

#endif
