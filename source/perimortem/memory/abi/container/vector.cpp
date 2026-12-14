// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/memory/abi/container/vector.h"

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/callback.hpp"
#include "perimortem/memory/container/vector.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;

template <typename type>
class Vector : public Container::Vector<type, Allocator::Callback<type>> {
 public:
  Vector(perimortem_allocator allocator)
      : Container::Vector<type, Allocator::Callback<type>>(Allocator::Callback<type>(
            allocator.context,
            allocator.allocate,
            allocator.release,
            allocator.growth)) {}
};

template <typename type, typename record_type>
static auto from_abi(record_type& record) -> Vector<type>& {
  void* storage = record.storage;
  return *__builtin_launder(Data::cast<Vector<type>>(storage));
}

template <typename type, typename record_type>
static auto from_abi(const record_type& record) -> const Vector<type>& {
  const void* storage = record.storage;
  return *__builtin_launder(Data::cast<Vector<type>>(storage));
}

#define PERIMORTEM_DEFINE_VECTOR(type, suffix)                                                     \
  static_assert(sizeof(Vector<type>) <= sizeof(perimortem_vector_##suffix));                       \
  static_assert(alignof(Vector<type>) <= alignof(perimortem_vector_##suffix));                     \
  auto perimortem_vector_##suffix##_initialize(                                                    \
      perimortem_vector_##suffix* destination, perimortem_allocator allocator) -> U8 {             \
    if (!destination || !allocator.allocate || !allocator.release) {                               \
      return 0;                                                                                    \
    }                                                                                              \
    const auto initialize = [&] { return Vector<type>(allocator); };                               \
    Toolchain::Memory::Lifetime::construct<Vector<type>>(destination->storage, initialize);        \
    return 1;                                                                                      \
  }                                                                                                \
  auto perimortem_vector_##suffix##_destroy(perimortem_vector_##suffix* vector) -> void {          \
    from_abi<type>(*vector).~Vector();                                                             \
  }                                                                                                \
  auto perimortem_vector_##suffix##_get_capacity(const perimortem_vector_##suffix* vector)         \
      -> U64 {                                                                                     \
    return from_abi<type>(*vector).get_capacity();                                                 \
  }                                                                                                \
  auto perimortem_vector_##suffix##_get_view(const perimortem_vector_##suffix* vector)             \
      -> perimortem_view_vector_##suffix {                                                         \
    const auto view = from_abi<type>(*vector).get_view();                                          \
    return perimortem_view_vector_##suffix(view.get_data(), view.get_size());                      \
  }                                                                                                \
  auto perimortem_vector_##suffix##_get_access(perimortem_vector_##suffix* vector)                 \
      -> perimortem_access_vector_##suffix {                                                       \
    auto access = from_abi<type>(*vector).get_access();                                            \
    return perimortem_access_vector_##suffix(access.get_data(), access.get_size());                \
  }                                                                                                \
  auto perimortem_vector_##suffix##_resize(perimortem_vector_##suffix* vector, U64 size) -> void { \
    from_abi<type>(*vector).resize(size);                                                          \
  }                                                                                                \
  auto perimortem_vector_##suffix##_forgetful_resize(perimortem_vector_##suffix* vector, U64 size) \
      -> void {                                                                                    \
    from_abi<type>(*vector).forgetful_resize(size);                                                \
  }                                                                                                \
  auto perimortem_vector_##suffix##_insert(perimortem_vector_##suffix* vector, type value)         \
      -> void {                                                                                    \
    from_abi<type>(*vector).insert(value);                                                         \
  }                                                                                                \
  auto perimortem_vector_##suffix##_remove_stable(perimortem_vector_##suffix* vector, U64 index)   \
      -> U8 {                                                                                      \
    return from_abi<type>(*vector).remove_stable(index).value;                                     \
  }                                                                                                \
  auto perimortem_vector_##suffix##_clear(perimortem_vector_##suffix* vector) -> void {            \
    from_abi<type>(*vector).clear();                                                               \
  }                                                                                                \
  auto perimortem_vector_##suffix##_reset(perimortem_vector_##suffix* vector) -> void {            \
    from_abi<type>(*vector).reset();                                                               \
  }

PERIMORTEM_DEFINE_VECTOR(U8, u8)
PERIMORTEM_DEFINE_VECTOR(U16, u16)
PERIMORTEM_DEFINE_VECTOR(U32, u32)
PERIMORTEM_DEFINE_VECTOR(U64, u64)
PERIMORTEM_DEFINE_VECTOR(S8, s8)
PERIMORTEM_DEFINE_VECTOR(S16, s16)
PERIMORTEM_DEFINE_VECTOR(S32, s32)
PERIMORTEM_DEFINE_VECTOR(S64, s64)
PERIMORTEM_DEFINE_VECTOR(R32, r32)
PERIMORTEM_DEFINE_VECTOR(R64, r64)
PERIMORTEM_DEFINE_VECTOR(U64, count)
PERIMORTEM_DEFINE_VECTOR(void*, handle)

#undef PERIMORTEM_DEFINE_VECTOR
