// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_VIEW_MATRIX_H
#define PERIMORTEM_CORE_VIEW_MATRIX_H

#include "perimortem/core/abi/view/vector.h"

typedef struct perimortem_matrix_size_2d {
  U32 axes[2];
} perimortem_matrix_size_2d;

typedef struct perimortem_matrix_size_3d {
  U32 axes[3];
} perimortem_matrix_size_3d;

typedef struct perimortem_matrix_point_2d {
  S64 axes[2];
} perimortem_matrix_point_2d;

typedef struct perimortem_matrix_point_3d {
  S64 axes[3];
} perimortem_matrix_point_3d;

// Matrix reads a Vector through two or three coordinates. Axis zero is contiguous. Each later axis
// advances by the product of the earlier extents. Use records returned by create or by projecting a
// Matrix Access. Their values share the original Vector's storage.
//
// Creation clears the shape when its product overflows Count or differs from the Vector length.
// Valid shapes with a zero axis keep their extents. Indexing returns the element type's zero value
// for a coordinate outside the shape.
#define PERIMORTEM_DECLARE_VIEW_MATRIX(type, suffix, rank)                                \
  typedef struct perimortem_view_matrix_##rank##d_##suffix {                              \
    perimortem_matrix_size_##rank##d size;                                                \
    perimortem_view_vector_##suffix values;                                               \
  } perimortem_view_matrix_##rank##d_##suffix;                                            \
  C_LINKAGE EXPORTED(PERIMORTEM) perimortem_view_matrix_##rank##d_##suffix                \
      perimortem_view_matrix_##rank##d_##suffix##_create(                                 \
          perimortem_matrix_size_##rank##d size, perimortem_view_vector_##suffix values); \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                          \
  type perimortem_view_matrix_##rank##d_##suffix##_get(                                   \
      perimortem_view_matrix_##rank##d_##suffix matrix, perimortem_matrix_point_##rank##d point);

PERIMORTEM_DECLARE_VIEW_MATRIX(U8, u8, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(U16, u16, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(U32, u32, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(U64, u64, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(S8, s8, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(S16, s16, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(S32, s32, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(S64, s64, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(R32, r32, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(R64, r64, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(ABI_CONTRACT(Count, U64), count, 2)
PERIMORTEM_DECLARE_VIEW_MATRIX(void*, handle, 2)

PERIMORTEM_DECLARE_VIEW_MATRIX(U8, u8, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(U16, u16, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(U32, u32, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(U64, u64, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(S8, s8, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(S16, s16, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(S32, s32, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(S64, s64, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(R32, r32, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(R64, r64, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(ABI_CONTRACT(Count, U64), count, 3)
PERIMORTEM_DECLARE_VIEW_MATRIX(void*, handle, 3)

#undef PERIMORTEM_DECLARE_VIEW_MATRIX

#endif
