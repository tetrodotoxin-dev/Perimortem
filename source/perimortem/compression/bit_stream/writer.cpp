// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/compression/bit_stream/writer.hpp"

#include "perimortem/core/data.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Compression;

// Append complete bytes from the accumulator to the output buffer.
// Leaves at most 7 bits (the partial final byte) in the accumulator.
//
// Numeric shifts keep the next stream byte in the accumulator's least
// significant bits. Appending that byte directly establishes the RFC 1951 bit
// order independently of the host's object representation.
auto BitStream::Writer::drain() -> void {
  while (bits >= 8) {
    output.append(U8(accumulator & 0xFF));
    accumulator >>= 8;
    bits -= 8;
  }
}

auto BitStream::Writer::write_bits(U32 value, Count length) -> void {
  if (length == 0) {
    return;
  }

  accumulator |= U64(value) << bits;
  bits += length;
  if (bits >= 8) {
    drain();
  }
}

// Huffman codes stored in the Huffman table are already bit reversed into
// stream order so they slot directly into the accumulator without further
// reversal.
auto BitStream::Writer::write_code(U32 code, Count length) -> void {
  write_bits(code, length);
}

auto BitStream::Writer::flush() -> void {
  if (bits > 0) {
    output.append(U8(accumulator & 0xFF));
    accumulator = 0;
    bits = 0;
  }
}
