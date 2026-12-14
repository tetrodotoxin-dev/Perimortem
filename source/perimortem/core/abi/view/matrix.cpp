// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/view/matrix.h"

#include "perimortem/core/math/point.hpp"
#include "perimortem/core/math/size.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/matrix.hpp"

using namespace Perimortem::Core;

template <typename element_type, Count dimensions, typename vector_type>
static constexpr auto from_abi(const U32 (&extents)[dimensions], vector_type source)
    -> View::Matrix<element_type, dimensions> {
  Storage::Vector<U32, dimensions> axes;
  for (Count axis = 0; axis < dimensions; ++axis) {
    axes[axis] = extents[axis];
  }

  const Math::Size<U32, dimensions> size(axes);
  if (source.size == 0) {
    return View::Matrix<element_type, dimensions>(size, View::Vector<element_type>());
  }

  return View::Matrix<element_type, dimensions>(
      size, View::Vector<element_type>(source.data[0], source.size));
}

template <Count dimensions, typename record_type, typename vector_type, typename matrix_type>
static constexpr auto to_abi(matrix_type matrix) -> record_type {
  record_type result;
  const auto values = matrix.get_values();
  result.values = vector_type(values.get_data(), values.get_size());
  for (Count axis = 0; axis < dimensions; ++axis) {
    result.size.axes[axis] = matrix.get_extent(axis);
  }

  return result;
}

#define PERIMORTEM_DEFINE_VIEW_MATRIX(type, suffix, rank)                                        \
  auto perimortem_view_matrix_##rank##d_##suffix##_create(                                       \
      perimortem_matrix_size_##rank##d size, perimortem_view_vector_##suffix values)             \
      -> perimortem_view_matrix_##rank##d_##suffix {                                             \
    return to_abi<                                                                               \
        rank, perimortem_view_matrix_##rank##d_##suffix, perimortem_view_vector_##suffix>(       \
        from_abi<type, rank>(size.axes, values));                                                \
  }                                                                                              \
  auto perimortem_view_matrix_##rank##d_##suffix##_get(                                          \
      perimortem_view_matrix_##rank##d_##suffix matrix, perimortem_matrix_point_##rank##d point) \
      -> type {                                                                                  \
    Math::Point<S64, rank> coordinate;                                                           \
    for (Count axis = 0; axis < rank; ++axis) {                                                  \
      coordinate[axis] = point.axes[axis];                                                       \
    }                                                                                            \
    return from_abi<type, rank>(matrix.size.axes, matrix.values)[coordinate];                    \
  }

PERIMORTEM_DEFINE_VIEW_MATRIX(U8, u8, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(U16, u16, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(U32, u32, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(U64, u64, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(S8, s8, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(S16, s16, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(S32, s32, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(S64, s64, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(R32, r32, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(R64, r64, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(U64, count, 2)
PERIMORTEM_DEFINE_VIEW_MATRIX(void*, handle, 2)

PERIMORTEM_DEFINE_VIEW_MATRIX(U8, u8, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(U16, u16, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(U32, u32, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(U64, u64, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(S8, s8, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(S16, s16, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(S32, s32, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(S64, s64, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(R32, r32, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(R64, r64, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(U64, count, 3)
PERIMORTEM_DEFINE_VIEW_MATRIX(void*, handle, 3)

#undef PERIMORTEM_DEFINE_VIEW_MATRIX
