// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/compression/zlib.hpp"

#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Compression;

// Returns True only for a complete zlib header using Deflate with a valid
// FCHECK value and no preset dictionary. These stream boundaries apply in
// release builds before the bit reader consumes payload data.
auto Zlib::validate_header(View::Bytes source) -> Bool {
  constexpr Count deflate_min_input_size = 7;
  constexpr U8 deflate_compression_method = 8;
  constexpr U32 deflate_fcheck_modulus = 31;
  if (source.get_size() < deflate_min_input_size) [[unlikely]] {
    Diagnostics::Log::error("Compression: Input too short to be a valid deflate stream"_view);
    return False;
  }

  U8 deflate_cmf = source[0];
  U8 deflate_flag = source[1];
  if ((deflate_cmf & 0x0F) != deflate_compression_method) [[unlikely]] {
    Diagnostics::Log::error("Compression: Unsupported compression method in deflate header"_view);
    return False;
  }

  if (((U32(deflate_cmf) * 256 + deflate_flag) % deflate_fcheck_modulus) != 0) [[unlikely]] {
    Diagnostics::Log::error("Compression: Deflate header integrity check failed"_view);
    return False;
  }

  if (deflate_flag & 0x20) [[unlikely]] {
    Diagnostics::Log::error("Compression: Preset dictionary is not supported"_view);
    return False;
  }

  return True;
}

// Compute the zlib trailer's Adler32 over uncompressed bytes. The standard 5552
// byte batches amortize modulus operations while bounding both running sums.
auto Zlib::calculate_checksum(View::Bytes data) -> U32 {
  constexpr U64 adler_modulus = 65521;
  constexpr Count batch_size = 5552;
  U64 s1 = 1;
  U64 s2 = 0;
  const U8* source_pointer = data.get_data();
  Count remaining = data.get_size();
  while (remaining >= batch_size) {
    for (Count i = 0; i < batch_size; i++) {
      s1 += source_pointer[i];
      s2 += s1;
    }

    s1 %= adler_modulus;
    s2 %= adler_modulus;
    source_pointer += batch_size;
    remaining -= batch_size;
  }

  for (Count i = 0; i < remaining; i++) {
    s1 += source_pointer[i];
    s2 += s1;
  }

  s1 %= adler_modulus;
  s2 %= adler_modulus;
  return U32((s2 << 16) | s1);
}
