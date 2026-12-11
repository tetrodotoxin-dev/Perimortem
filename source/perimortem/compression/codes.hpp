// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "perimortem/core/storage/vector.hpp"

namespace Perimortem::Compression::Codes {
// Distance codes zero through twenty nine use base distances and extra bits.
inline constexpr Core::Storage::Vector<U16, 30> distance_base = {{
  1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
  193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577,
}};

// RFC 1951 requires dynamic headers to transmit code length code lengths in
// this order. The permutation places repeat symbols and central bit lengths
// first so HCLEN can omit a zero suffix. Encoder and decoder must not
// substitute numeric symbol order.
inline constexpr Core::Storage::Vector<U8, 19> code_length_order = {{
  16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
}};

enum class BlockType : U8 {
  Stored = 0,
  FixedHuffman = 1,
  DynamicHuffman = 2,
};

enum class Encodings : U16 {
  Standard = 15,
  Repeat = 16,
  ShortZeros = 17,
  LongZeros = 18,
};

// Length codes 257 through 285 use base lengths and extra bits.
inline constexpr Core::Storage::Vector<U16, 29> length_base = {{
  3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23,  27,
  31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258,
}};

inline constexpr Core::Storage::Vector<U8, 29> length_extra_bits = {{
  0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0,
}};

}  // namespace Perimortem::Compression::Codes
