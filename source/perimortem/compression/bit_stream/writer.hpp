// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "perimortem/core/access/bytes.hpp"

namespace Perimortem::Compression::BitStream {
// Writer packs DEFLATE fields into a fixed destination. If a field needs more
// space, the writer becomes invalid and keeps all later writes within the range.
//
// Each byte is filled starting from its least significant bit, and Huffman
// codes are written from the most significant bit to match canonical decode
// order.
//
// A 64 bit accumulator buffers bits until complete bytes can be appended.
// Deflate supplies no more than the 32 bits represented by each U32 argument.
// Keeping that bound at the call sites avoids another branch for every encoded
// field. Huffman::encode_symbol returns reversed stream bits, making
// `write_code` a direct alias for `write_bits`.
class Writer {
 public:
  Writer(Core::Access::Bytes output) : output(output) {}

  // Writes at most 32 low order bits of `value` least significant bit first.
  // Extra bits and block headers use this ordering directly.
  auto write_bits(U32 value, Count length) -> void;
  auto write_code(U32 code, Count length) -> void;
  auto flush() -> void;
  auto get_size() const -> Count { return cursor; }

  auto is_valid() const -> Bool { return valid; }

 private:
  auto drain() -> void;

  Core::Access::Bytes output;
  Count cursor = 0;
  U64 accumulator = 0;
  Count bits = 0;
  Bool valid = True;
};

}  // namespace Perimortem::Compression::BitStream
