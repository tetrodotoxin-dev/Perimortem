// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/container/resizable.hpp"

namespace Perimortem::Serialization::Stream {
// Textual appends formatted values and raw bytes at the buffer's current end. Streams can share a
// destination when writes run in sequence.
//
// Each append can move the buffer, so a source View must refer to separate storage. A failed append
// preserves the prefix and size, and later appends leave the buffer alone.
class Textual {
 public:
  constexpr Textual(Memory::Container::Resizable<Core::Access::Bytes> output) : output(output) {}

  Textual(const Textual&) = delete;
  auto operator=(const Textual&) -> Textual& = delete;

  EXPORTED(PERIMORTEM) auto operator<<(Bool flag) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(U8 byte) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(U16 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(U32 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(U64 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(S8 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(S16 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(S32 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(S64 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(R32 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(R64 value) -> Textual&;
  EXPORTED(PERIMORTEM) auto operator<<(Perimortem::Core::View::Bytes raw) -> Textual&;
  auto operator<<(const char* raw) -> Textual& = delete;

  auto get_size() const -> Count { return output.get_size(); }

  constexpr auto is_valid() const -> Bool { return valid_state; }

 private:
  Memory::Container::Resizable<Core::Access::Bytes> output;
  Bool valid_state = True;
};

}  // namespace Perimortem::Serialization::Stream
