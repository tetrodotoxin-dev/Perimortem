// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/memory/abi/container/bytes.h"

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/allocator/callback.hpp"
#include "perimortem/memory/container/bytes.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;

class Bytes : public Container::Bytes<Allocator::Callback<U8>> {
 public:
  Bytes(perimortem_allocator allocator)
      : Container::Bytes<Allocator::Callback<U8>>(Allocator::Callback<U8>(
            allocator.context,
            allocator.allocate,
            allocator.release,
            allocator.growth)) {}
};

static_assert(sizeof(Bytes) <= sizeof(perimortem_bytes));
static_assert(alignof(Bytes) <= alignof(perimortem_bytes));

static auto from_abi(perimortem_bytes& bytes) -> Bytes& {
  void* storage = bytes.storage;
  return *__builtin_launder(Data::cast<Bytes>(storage));
}

static auto from_abi(const perimortem_bytes& bytes) -> const Bytes& {
  const void* storage = bytes.storage;
  return *__builtin_launder(Data::cast<Bytes>(storage));
}

static constexpr auto from_abi(perimortem_view_bytes source) -> View::Bytes {
  return source.size == 0 ? View::Bytes() : View::Bytes(source.data[0], source.size);
}

auto perimortem_bytes_initialize(perimortem_bytes* destination, perimortem_allocator allocator)
    -> U8 {
  if (!destination || !allocator.allocate || !allocator.release) {
    return 0;
  }

  const auto initialize = [&] { return Bytes(allocator); };

  Toolchain::Memory::Lifetime::construct<Bytes>(destination->storage, initialize);
  return 1;
}

auto perimortem_bytes_destroy(perimortem_bytes* bytes) -> void {
  from_abi(*bytes).~Bytes();
}

auto perimortem_bytes_get_size(const perimortem_bytes* bytes) -> U64 {
  return from_abi(*bytes).get_size();
}

auto perimortem_bytes_get_capacity(const perimortem_bytes* bytes) -> U64 {
  return from_abi(*bytes).get_capacity();
}

auto perimortem_bytes_get_view(const perimortem_bytes* bytes) -> perimortem_view_bytes {
  const auto view = from_abi(*bytes).get_view();
  return perimortem_view_bytes(view.get_data(), view.get_size());
}

auto perimortem_bytes_get_access(perimortem_bytes* bytes) -> perimortem_option_access_bytes {
  const auto present = [](Access::Bytes access) {
    return perimortem_option_access_bytes(access.get_data(), access.get_size());
  };

  const auto absent = [] { return perimortem_option_access_bytes(); };

  return from_abi(*bytes).get_access().visit(present, absent);
}

auto perimortem_bytes_get_resizable(perimortem_bytes* bytes) -> perimortem_resizable_bytes {
  const auto resize = [](void* context, U64 size) {
    const auto access = perimortem_bytes_resize(Data::cast<perimortem_bytes>(context), size);
    return perimortem_option_access_bytes(access.data, access.size);
  };

  const auto forgetful_resize = [](void* context, U64 size) {
    const auto access =
        perimortem_bytes_forgetful_resize(Data::cast<perimortem_bytes>(context), size);
    return perimortem_option_access_bytes(access.data, access.size);
  };

  const auto get_size = [](const void* context) {
    return perimortem_bytes_get_size(Data::cast<perimortem_bytes>(context));
  };

  const auto clear = [](void* context) {
    perimortem_bytes_clear(Data::cast<perimortem_bytes>(context));
  };

  return perimortem_resizable_bytes(bytes, resize, forgetful_resize, get_size, clear);
}

auto perimortem_bytes_resize(perimortem_bytes* bytes, U64 size) -> perimortem_access_bytes {
  auto access = from_abi(*bytes).resize(size);
  return perimortem_access_bytes(access.get_data(), access.get_size());
}

auto perimortem_bytes_forgetful_resize(perimortem_bytes* bytes, U64 size)
    -> perimortem_access_bytes {
  auto access = from_abi(*bytes).forgetful_resize(size);
  return perimortem_access_bytes(access.get_data(), access.get_size());
}

auto perimortem_bytes_clear(perimortem_bytes* bytes) -> void {
  from_abi(*bytes).clear();
}

auto perimortem_bytes_reset(perimortem_bytes* bytes) -> void {
  from_abi(*bytes).reset();
}

auto perimortem_bytes_copy(perimortem_bytes* bytes, perimortem_view_bytes source) -> void {
  from_abi(*bytes).copy(from_abi(source));
}

auto perimortem_bytes_concat(perimortem_bytes* bytes, perimortem_view_bytes source) -> void {
  from_abi(*bytes).concat(from_abi(source));
}
