// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/access/vector.h"

#include "perimortem/core/access/vector.hpp"

using namespace Perimortem::Core;

template <typename record_type, typename element_type>
static constexpr auto to_abi(Access::Vector<element_type> access) -> record_type {
  return record_type(access.get_data(), access.get_size());
}

#define PERIMORTEM_DEFINE_ACCESS_VECTOR(type, record, view_record)        \
  static constexpr auto from_abi(record access) -> Access::Vector<type> { \
    return Access::Vector<type>(access.data, access.size);                \
  }                                                                       \
  auto record##_create(type* data, U64 size) -> record {                  \
    return to_abi<record>(Access::Vector<type>(data, size));              \
  }                                                                       \
  auto record##_get_data(record access) -> type* {                        \
    return from_abi(access).get_data();                                   \
  }                                                                       \
  auto record##_get_size(record access) -> U64 {                          \
    return from_abi(access).get_size();                                   \
  }                                                                       \
  auto record##_is_empty(record access) -> U8 {                           \
    return from_abi(access).is_empty().value;                             \
  }                                                                       \
  auto record##_get(record access, U64 index) -> type* {                  \
    const auto found = [](type& value) { return &value; };                \
    const auto missing = []() -> type* { return nullptr; };               \
    return from_abi(access)[index].visit(found, missing);                 \
  }                                                                       \
  auto record##_slice(record access, U64 start, U64 size) -> record {     \
    return to_abi<record>(from_abi(access).slice(start, size));           \
  }                                                                       \
  auto record##_get_view(record access) -> view_record {                  \
    const auto view = from_abi(access).get_view();                        \
    return view_record(view.get_data(), view.get_size());                 \
  }

PERIMORTEM_DEFINE_ACCESS_VECTOR(U8, perimortem_access_vector_u8, perimortem_view_vector_u8)
PERIMORTEM_DEFINE_ACCESS_VECTOR(U16, perimortem_access_vector_u16, perimortem_view_vector_u16)
PERIMORTEM_DEFINE_ACCESS_VECTOR(U32, perimortem_access_vector_u32, perimortem_view_vector_u32)
PERIMORTEM_DEFINE_ACCESS_VECTOR(U64, perimortem_access_vector_u64, perimortem_view_vector_u64)
PERIMORTEM_DEFINE_ACCESS_VECTOR(S8, perimortem_access_vector_s8, perimortem_view_vector_s8)
PERIMORTEM_DEFINE_ACCESS_VECTOR(S16, perimortem_access_vector_s16, perimortem_view_vector_s16)
PERIMORTEM_DEFINE_ACCESS_VECTOR(S32, perimortem_access_vector_s32, perimortem_view_vector_s32)
PERIMORTEM_DEFINE_ACCESS_VECTOR(S64, perimortem_access_vector_s64, perimortem_view_vector_s64)
PERIMORTEM_DEFINE_ACCESS_VECTOR(R32, perimortem_access_vector_r32, perimortem_view_vector_r32)
PERIMORTEM_DEFINE_ACCESS_VECTOR(R64, perimortem_access_vector_r64, perimortem_view_vector_r64)
PERIMORTEM_DEFINE_ACCESS_VECTOR(U64, perimortem_access_vector_count, perimortem_view_vector_count)
PERIMORTEM_DEFINE_ACCESS_VECTOR(
    void*,
    perimortem_access_vector_handle,
    perimortem_view_vector_handle)

#undef PERIMORTEM_DEFINE_ACCESS_VECTOR
