// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/view/vector.h"

#include "perimortem/core/view/vector.hpp"

using namespace Perimortem::Core;

#define PERIMORTEM_DEFINE_VIEW_VECTOR(type, record)                     \
  static constexpr auto from_abi(record view) -> View::Vector<type> {   \
    if (view.size == 0) {                                               \
      return View::Vector<type>();                                      \
    }                                                                   \
    return View::Vector<type>(view.data[0], view.size);                 \
  }                                                                     \
  static constexpr auto to_abi(View::Vector<type> view) -> record {     \
    return record(view.get_data(), view.get_size());                    \
  }                                                                     \
  auto record##_create(const type* data, Count size) -> record {        \
    if (data == nullptr && size != 0) {                                 \
      return record(nullptr, 1);                                        \
    }                                                                   \
    return to_abi(from_abi(record(data, size)));                        \
  }                                                                     \
  auto record##_get_data(record view) -> const type* {                  \
    return from_abi(view).get_data();                                   \
  }                                                                     \
  auto record##_get_size(record view) -> Count {                        \
    return from_abi(view).get_size();                                   \
  }                                                                     \
  auto record##_is_empty(record view) -> U8 {                           \
    return from_abi(view).is_empty().value;                             \
  }                                                                     \
  auto record##_get(record view, Count index) -> type {                 \
    return from_abi(view)[index];                                       \
  }                                                                     \
  auto record##_slice(record view, Count start, Count size) -> record { \
    return to_abi(from_abi(view).slice(start, size));                   \
  }                                                                     \
  auto record##_equal(record left, record right) -> U8 {                \
    const auto equal = from_abi(left) == from_abi(right);               \
    return equal.value;                                                 \
  }                                                                     \
  auto record##_not_equal(record left, record right) -> U8 {            \
    const auto different = !(from_abi(left) == from_abi(right));        \
    return different.value;                                             \
  }

PERIMORTEM_DEFINE_VIEW_VECTOR(U8, perimortem_view_vector_u8)
PERIMORTEM_DEFINE_VIEW_VECTOR(U16, perimortem_view_vector_u16)
PERIMORTEM_DEFINE_VIEW_VECTOR(U32, perimortem_view_vector_u32)
PERIMORTEM_DEFINE_VIEW_VECTOR(U64, perimortem_view_vector_u64)
PERIMORTEM_DEFINE_VIEW_VECTOR(S8, perimortem_view_vector_s8)
PERIMORTEM_DEFINE_VIEW_VECTOR(S16, perimortem_view_vector_s16)
PERIMORTEM_DEFINE_VIEW_VECTOR(S32, perimortem_view_vector_s32)
PERIMORTEM_DEFINE_VIEW_VECTOR(S64, perimortem_view_vector_s64)
PERIMORTEM_DEFINE_VIEW_VECTOR(R32, perimortem_view_vector_r32)
PERIMORTEM_DEFINE_VIEW_VECTOR(R64, perimortem_view_vector_r64)

#undef PERIMORTEM_DEFINE_VIEW_VECTOR
