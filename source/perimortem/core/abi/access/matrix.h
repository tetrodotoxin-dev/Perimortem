// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_ACCESS_MATRIX_H
#define PERIMORTEM_CORE_ACCESS_MATRIX_H

#include "perimortem/core/abi/access/vector.h"
#include "perimortem/core/abi/view/matrix.h"

// Matrix Access gives writable access to the same row or plane order as Matrix View. Pass a present
// Vector to create. A shape with the wrong value count or an overflowing product returns an empty
// record with all extents zero. Valid empty shapes keep their extents.
//
// Indexing returns the element address or null outside the shape. The read projection shares both
// the shape and storage, so later writes remain visible in the View.
#define PERIMORTEM_DECLARE_ACCESS_MATRIX(type, suffix, rank)                                \
  typedef struct perimortem_access_matrix_##rank##d_##suffix {                              \
    perimortem_matrix_size_##rank##d size;                                                  \
    perimortem_access_vector_##suffix values;                                               \
  } perimortem_access_matrix_##rank##d_##suffix;                                            \
  C_LINKAGE EXPORTED(PERIMORTEM) perimortem_access_matrix_##rank##d_##suffix                \
      perimortem_access_matrix_##rank##d_##suffix##_create(                                 \
          perimortem_matrix_size_##rank##d size, perimortem_access_vector_##suffix values); \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  type* perimortem_access_matrix_##rank##d_##suffix##_get(                                  \
      perimortem_access_matrix_##rank##d_##suffix matrix,                                   \
      perimortem_matrix_point_##rank##d point);                                             \
  C_LINKAGE EXPORTED(PERIMORTEM) perimortem_view_matrix_##rank##d_##suffix                  \
      perimortem_access_matrix_##rank##d_##suffix##_get_view(                               \
          perimortem_access_matrix_##rank##d_##suffix matrix);

PERIMORTEM_DECLARE_ACCESS_MATRIX(U8, u8, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(U16, u16, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(U32, u32, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(U64, u64, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(S8, s8, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(S16, s16, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(S32, s32, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(S64, s64, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(R32, r32, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(R64, r64, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(ABI_CONTRACT(Count, U64), count, 2)
PERIMORTEM_DECLARE_ACCESS_MATRIX(void*, handle, 2)

PERIMORTEM_DECLARE_ACCESS_MATRIX(U8, u8, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(U16, u16, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(U32, u32, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(U64, u64, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(S8, s8, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(S16, s16, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(S32, s32, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(S64, s64, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(R32, r32, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(R64, r64, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(ABI_CONTRACT(Count, U64), count, 3)
PERIMORTEM_DECLARE_ACCESS_MATRIX(void*, handle, 3)

#undef PERIMORTEM_DECLARE_ACCESS_MATRIX

#endif
