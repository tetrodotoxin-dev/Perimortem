// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/filesystem/path.h"

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/values.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/system/filesystem/path.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

static constexpr auto from_abi(perimortem_view_bytes bytes) -> View::Bytes {
  if (!bytes.data || bytes.size == 0) {
    return View::Bytes();
  }

  return View::Bytes(bytes.data[0], bytes.size);
}

static auto native_to_abi(Filesystem::View::Path path) -> perimortem_view_bytes {
  const auto location = path.get_view();
  return perimortem_view_bytes(location.get_data(), location.get_size());
}

static auto to_abi(Filesystem::View::Path path) -> perimortem_filesystem_view_path {
  return perimortem_filesystem_view_path(native_to_abi(path));
}

auto perimortem_filesystem_path_static_decode(
    perimortem_view_bytes source,
    perimortem_access_bytes destination) -> perimortem_filesystem_view_path {
  if (!destination.data) {
    return {};
  }

  const Access::Bytes output(*destination.data, destination.size);
  const auto decoded = Filesystem::Path<>::decode(from_abi(source), output);
  const auto encoded = [](Filesystem::View::Path path) { return to_abi(path); };

  const auto unavailable = [] { return perimortem_filesystem_view_path(); };

  return decoded.visit(encoded, unavailable);
}

template <typename path_type, typename... configuration_type>
static auto
    decode_path(U8* destination, perimortem_view_bytes source, configuration_type&... configuration)
        -> U8 {
  auto decoded = path_type::decode(from_abi(source), configuration...);
  const auto construct = [&](path_type& path) -> U8 {
    const auto transfer = [&] { return path_type(Data::take(path)); };

    Toolchain::Memory::Lifetime::construct<path_type>(destination, transfer);
    return 1;
  };

  const auto missing = [] { return U8(0); };

  return decoded.visit(construct, missing);
}

class PathCopySource final : public Filesystem::View::Path {
 public:
  // Copy requires a validated source record whose range includes its trailing zero.
  explicit constexpr PathCopySource(perimortem_view_bytes native)
      : Filesystem::View::Path(from_abi(native)) {}
};

template <typename path_type, typename... configuration_type>
static auto copy_path(
    U8* destination,
    perimortem_filesystem_view_path source,
    configuration_type&... configuration) -> void {
  const auto copy = [&] { return path_type(PathCopySource(source.native), configuration...); };

  Toolchain::Memory::Lifetime::construct<path_type>(destination, copy);
}

auto perimortem_filesystem_path_thread_decode(
    perimortem_view_bytes source,
    perimortem_filesystem_path_thread* destination) -> U8 {
  return decode_path<Filesystem::Path<Thread::Bytes>>(destination->storage, source);
}

auto perimortem_filesystem_path_global_decode(
    perimortem_view_bytes source,
    perimortem_filesystem_path_global* destination) -> U8 {
  return decode_path<Filesystem::Path<Global::Bytes>>(destination->storage, source);
}

auto perimortem_filesystem_path_managed_decode(
    perimortem_view_bytes source,
    perimortem_arena* arena,
    perimortem_filesystem_path_managed* destination) -> U8 {
  if (!arena) {
    return 0;
  }

  void* storage = arena;
  auto& allocator = *Data::cast<Allocator::Arena>(storage);
  return decode_path<Filesystem::Path<Managed::Bytes>>(destination->storage, source, allocator);
}

#define PERIMORTEM_DEFINE_OWNED_PATH(record, bytes_type)                                           \
  static_assert(sizeof(record) == sizeof(Filesystem::Path<bytes_type>));                           \
  static_assert(alignof(record) == alignof(Filesystem::Path<bytes_type>));                         \
  static auto from_abi(record& location) -> Filesystem::Path<bytes_type>& {                        \
    void* storage = location.storage;                                                              \
    return *__builtin_launder(Data::cast<Filesystem::Path<bytes_type>>(storage));                  \
  }                                                                                                \
  static auto from_abi(const record& location) -> const Filesystem::Path<bytes_type>& {            \
    const void* storage = location.storage;                                                        \
    return *__builtin_launder(Data::cast<Filesystem::Path<bytes_type>>(storage));                  \
  }                                                                                                \
  auto record##_get_view(const record* location) -> perimortem_filesystem_view_path {              \
    return to_abi(from_abi(*location).get_view());                                                 \
  }                                                                                                \
  auto record##_append(record* location, perimortem_view_bytes suffix) -> U8 {                     \
    return from_abi(*location).append(from_abi(suffix)).value;                                     \
  }                                                                                                \
  auto record##_detach(record* location, Count layers) -> void {                                   \
    from_abi(*location).detach(layers);                                                            \
  }                                                                                                \
  auto record##_get_native(const record* location) -> perimortem_view_bytes {                      \
    return native_to_abi(from_abi(*location).get_view());                                          \
  }                                                                                                \
  auto record##_equal(const record* left, const record* right) -> U8 {                             \
    const auto equal = from_abi(*left) == from_abi(*right);                                        \
    return equal.value;                                                                            \
  }                                                                                                \
  auto record##_assign(record* destination, const record* source) -> void {                        \
    from_abi(*destination) = from_abi(*source);                                                    \
  }                                                                                                \
  auto record##_move_assign(record* destination, record* source) -> void {                         \
    if (destination != source) {                                                                   \
      from_abi(*destination) = Data::take(from_abi(*source));                                      \
      record##_destroy(source);                                                                    \
    }                                                                                              \
  }                                                                                                \
  auto record##_move(record* source, record* destination) -> void {                                \
    const auto move = [&] { return Filesystem::Path<bytes_type>(Data::take(from_abi(*source))); }; \
    Toolchain::Memory::Lifetime::construct<Filesystem::Path<bytes_type>>(                          \
        destination->storage, move);                                                               \
    record##_destroy(source);                                                                      \
  }                                                                                                \
  auto record##_destroy(record* location) -> void {                                                \
    Allocator::Values::destroy(&from_abi(*location), 1);                                           \
  }

PERIMORTEM_DEFINE_OWNED_PATH(perimortem_filesystem_path_thread, Thread::Bytes)
PERIMORTEM_DEFINE_OWNED_PATH(perimortem_filesystem_path_global, Global::Bytes)
PERIMORTEM_DEFINE_OWNED_PATH(perimortem_filesystem_path_managed, Managed::Bytes)

#undef PERIMORTEM_DEFINE_OWNED_PATH

auto perimortem_filesystem_path_thread_copy(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_path_thread* destination) -> void {
  copy_path<Filesystem::Path<Thread::Bytes>>(destination->storage, source);
}

auto perimortem_filesystem_path_global_copy(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_path_global* destination) -> void {
  copy_path<Filesystem::Path<Global::Bytes>>(destination->storage, source);
}

auto perimortem_filesystem_path_managed_copy(
    perimortem_filesystem_view_path source,
    perimortem_arena* arena,
    perimortem_filesystem_path_managed* destination) -> void {
  void* storage = arena;
  auto& allocator = *Data::cast<Allocator::Arena>(storage);
  copy_path<Filesystem::Path<Managed::Bytes>>(destination->storage, source, allocator);
}

auto perimortem_filesystem_path_managed_get_arena(
    const perimortem_filesystem_path_managed* location) -> perimortem_arena* {
  auto& arena = from_abi(*location).get_arena();
  void* storage = &arena;
  return Data::cast<perimortem_arena>(storage);
}
