// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/vector.hpp"
#include "perimortem/memory/container/resizable.hpp"

namespace Perimortem::Serialization::Stream {
// Binary appends packed values in the selected byte order at the buffer's current end. Streams can
// share a destination when writes run in sequence.
//
// Each append can move the buffer, so a source View must refer to separate storage. A failed append
// preserves the prefix and size, and later appends leave the buffer alone.
class Binary {
 public:
  constexpr Binary(
      Memory::Container::Resizable<Core::Access::Bytes> output,
      Core::Data::ByteOrder order)
      : output(output),
        order(order),
        valid_state(order == Core::Data::ByteOrder::Little || order == Core::Data::ByteOrder::Big) {
  }

  Binary(const Binary&) = delete;
  auto operator=(const Binary&) -> Binary& = delete;

  EXPORTED(PERIMORTEM) auto operator<<(U8 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(U16 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(U32 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(U64 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(S8 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(S16 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(S32 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(S64 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(R32 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(R64 value) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Bytes blob) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Vector<U8> blob) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Vector<U16> blob) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Vector<U32> blob) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Vector<U64> blob) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Vector<S8> blob) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Vector<S16> blob) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Vector<S32> blob) -> Binary&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Vector<S64> blob) -> Binary&;

  auto get_size() const -> Count { return output.get_size(); }

  constexpr auto is_valid() const -> Bool { return valid_state; }

 private:
  Memory::Container::Resizable<Core::Access::Bytes> output;
  Core::Data::ByteOrder order;
  Bool valid_state;
};

}  // namespace Perimortem::Serialization::Stream
