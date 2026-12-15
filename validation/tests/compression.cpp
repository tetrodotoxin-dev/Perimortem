// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "toolchain/validation/test.hpp"

#include "perimortem/compression/deflate.hpp"
#include "perimortem/compression/inflation.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "validation/tests/compression_c.h"
#include "validation/tests/log.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Compression;
using namespace Perimortem::Memory;
using namespace Perimortem::Tests;

using namespace Toolchain::Validation;

static Harness CompressionTests = {
  .name = "Compression",
  .setup = Log::begin,
  .teardown = Log::end,
};

VALIDATION_TEST(CompressionTests, c_abi) {
  EXPECT_EQ(perimortem_validation_compression(), U32(0));
}

// Known test blobs produced by zlib

// "Hello, Perimortem!"
static constexpr Storage::Bytes<26> hello_compressed = {{
  0x78, 0xDA, 0xF3, 0x48, 0xCD, 0xC9, 0xC9, 0xD7, 0x51, 0x08, 0x48, 0x2D, 0xCA,
  0xCC, 0xCD, 0x2F, 0x2A, 0x49, 0xCD, 0x55, 0x04, 0x00, 0x3D, 0x2E, 0x06, 0x86,
}};

static constexpr Storage::Bytes<18> hello_raw = {{
  0x48,
  0x65,
  0x6C,
  0x6C,
  0x6F,
  0x2C,
  0x20,
  0x50,
  0x65,
  0x72,
  0x69,
  0x6D,
  0x6F,
  0x72,
  0x74,
  0x65,
  0x6D,
  0x21,
}};

// Level zero encodes "Stored block test data ABCDEFGHIJ" as a stored block.
static constexpr Storage::Bytes<44> stored_compressed = {{
  0x78, 0x01, 0x01, 0x21, 0x00, 0xDE, 0xFF, 0x53, 0x74, 0x6F, 0x72, 0x65, 0x64, 0x20, 0x62,
  0x6C, 0x6F, 0x63, 0x6B, 0x20, 0x74, 0x65, 0x73, 0x74, 0x20, 0x64, 0x61, 0x74, 0x61, 0x20,
  0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0xC9, 0x70, 0x0B, 0x0E,
}};

static constexpr Storage::Bytes<33> stored_raw = {{
  0x53, 0x74, 0x6F, 0x72, 0x65, 0x64, 0x20, 0x62, 0x6C, 0x6F, 0x63,
  0x6B, 0x20, 0x74, 0x65, 0x73, 0x74, 0x20, 0x64, 0x61, 0x74, 0x61,
  0x20, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A,
}};

// 0xAB 0xCD repeated 50 times
static constexpr Storage::Bytes<13> repeat_compressed = {{
  0x78,
  0xDA,
  0x5B,
  0x7D,
  0x76,
  0x35,
  0xCD,
  0x21,
  0x00,
  0x7A,
  0x7C,
  0x49,
  0x71,
}};

// Empty input
static constexpr Storage::Bytes<8> empty_compressed = {{
  0x78,
  0xDA,
  0x03,
  0x00,
  0x00,
  0x00,
  0x00,
  0x01,
}};

// Single byte 0x42
static constexpr Storage::Bytes<9> single_compressed = {{
  0x78,
  0xDA,
  0x73,
  0x02,
  0x00,
  0x00,
  0x43,
  0x00,
  0x43,
}};

// Corrupt only the Adler32 trailer so inflation reaches checksum validation after decoding an
// otherwise valid payload.
static constexpr Storage::Bytes<26> bad_adler_compressed = {{
  0x78, 0xDA, 0xF3, 0x48, 0xCD, 0xC9, 0xC9, 0xD7, 0x51, 0x08, 0x48, 0x2D, 0xCA,
  0xCC, 0xCD, 0x2F, 0x2A, 0x49, 0xCD, 0x55, 0x04, 0x00, 0x3D, 0x2E, 0x06, 0x79,
}};

// Repeat requires an earlier code length. This dynamic header emits it first so inflation must
// reject the sequence before reading its repeat count.
static constexpr Storage::Bytes<10> repeat_without_previous = {{
  0x78,
  0x9C,
  0x05,
  0x00,
  0x02,
  0x24,
  0x00,
  0x00,
  0x00,
  0x01,
}};

// One zero length is accepted before an undefined code invalidates the bit reader. The rejected
// symbol must not become an unbounded fill count.
static constexpr Storage::Bytes<10> invalid_dynamic_symbol = {{
  0x78,
  0x9C,
  0x05,
  0x00,
  0x00,
  0x44,
  0x00,
  0x00,
  0x00,
  0x01,
}};

// Three one bit codes cannot share a two value prefix space. Reject the meta alphabet before
// constructing its internal Huffman tables.
static constexpr Storage::Bytes<10> overcommitted_meta_codes = {{
  0x78,
  0x9C,
  0x05,
  0x00,
  0x92,
  0x00,
  0x00,
  0x00,
  0x00,
  0x01,
}};

static auto matches_written(Storage::Option<Count> outcome, U64 expected) -> Bool {
  const auto selected = [expected](Count count) { return Bool(count == expected); };

  const auto missing = [] { return False; };

  return outcome.visit(selected, missing);
}

static auto compress(View::Bytes source, Access::Bytes output, Deflate::Level level)
    -> View::Bytes {
  const auto written = [output](Count count) { return output.get_view().slice(0, count); };

  const auto missing = [] { return View::Bytes(); };

  return Deflate::deflate(source, output, level).visit(written, missing);
}

VALIDATION_TEST(CompressionTests, dynamic_huffman) {
  Storage::Bytes<hello_raw.get_size()> out;
  ASSERT(matches_written(Inflation::inflate(hello_compressed, out.get_access()), out.get_size()));

  EXPECT_HEX(out.get_view(), hello_raw.get_view());
}

VALIDATION_TEST(CompressionTests, unaligned_input) {
  Storage::Bytes<hello_compressed.get_size() + 1> storage;
  Data::copy(
      storage.get_access().get_data() + 1, hello_compressed.get_view().get_data(),
      hello_compressed.get_size());

  Storage::Bytes<hello_raw.get_size()> out;
  const View::Bytes source(storage.get_access().get_data()[1], hello_compressed.get_size());
  ASSERT(matches_written(Inflation::inflate(source, out.get_access()), out.get_size()));

  EXPECT_HEX(out.get_view(), hello_raw.get_view());
}

VALIDATION_TEST(CompressionTests, stored_blocks) {
  Storage::Bytes<stored_raw.get_size()> out;
  ASSERT(matches_written(Inflation::inflate(stored_compressed, out.get_access()), out.get_size()));

  EXPECT_HEX(out.get_view(), stored_raw.get_view());
}

VALIDATION_TEST(CompressionTests, back_references) {
  Storage::Bytes<100> out;
  ASSERT(matches_written(Inflation::inflate(repeat_compressed, out.get_access()), out.get_size()));

  for (Count i = 0; i < 100; i += 2) {
    EXPECT_EQ(out.get_view().get_data()[i + 0], U8(0xAB));
    EXPECT_EQ(out.get_view().get_data()[i + 1], U8(0xCD));
  }
}

VALIDATION_TEST(CompressionTests, empty_content) {
  U8 output = 0;
  EXPECT(matches_written(Inflation::inflate(empty_compressed, Access::Bytes(output, 0)), 0));
}

VALIDATION_TEST(CompressionTests, inflate_single_byte) {
  Storage::Bytes<1> out;
  ASSERT(matches_written(Inflation::inflate(single_compressed, out.get_access()), out.get_size()));

  EXPECT_EQ(out.get_view().get_data()[0], U8(0x42));
}

VALIDATION_TEST(CompressionTests, truncated_input) {
  // Exercise the boundary immediately below the minimum zlib stream size.
  Storage::Bytes<256> output;
  const auto out = Inflation::inflate(hello_compressed.slice(0, 6), output.get_access());
  EXPECT_NOT(out);
  EXPECT(Log::error_contains("Compression: Input too short to be a valid deflate stream"_view));
}

VALIDATION_TEST(CompressionTests, bad_method) {
  Storage::Bytes<26> bad_cm = hello_compressed;

  // Corrupt the CM nibble to 9 (DEFLATE requires exactly 8).
  bad_cm[0] = (bad_cm[0] & 0xF0) | 0x09;

  Storage::Bytes<256> output;
  const auto out = Inflation::inflate(bad_cm, output.get_access());
  EXPECT_NOT(out);
  EXPECT(Log::error_contains("Compression: Unsupported compression method in deflate header"_view));
}

VALIDATION_TEST(CompressionTests, inflate_bad_checksum) {
  Storage::Bytes<256> output;
  const auto out = Inflation::inflate(bad_adler_compressed, output.get_access());
  EXPECT_NOT(out);
  EXPECT(Log::error_contains("Compression: Adler-32 checksum mismatch."_view));
}

VALIDATION_TEST(CompressionTests, inflate_without_checksum) {
  Storage::Bytes<hello_raw.get_size()> out;
  ASSERT(matches_written(
      Inflation::inflate(bad_adler_compressed, out.get_access(), False), out.get_size()));

  EXPECT_HEX(out.get_view(), hello_raw.get_view());
}

VALIDATION_TEST(CompressionTests, reject_repeat_without_previous) {
  Storage::Bytes<256> output;
  const auto out = Inflation::inflate(repeat_without_previous, output.get_access());

  EXPECT_NOT(out);
  EXPECT(Log::error_contains("Compression: dynamic Huffman block decompression failed"_view));
}

VALIDATION_TEST(CompressionTests, reject_invalid_dynamic_symbol) {
  Storage::Bytes<256> output;
  const auto out = Inflation::inflate(invalid_dynamic_symbol, output.get_access());

  EXPECT_NOT(out);
  EXPECT(Log::error_contains("Compression: dynamic Huffman block decompression failed"_view));
}

VALIDATION_TEST(CompressionTests, reject_overcommitted_meta_codes) {
  Storage::Bytes<256> output;
  const auto out = Inflation::inflate(overcommitted_meta_codes, output.get_access());

  EXPECT_NOT(out);
  EXPECT(Log::error_contains("Compression: dynamic Huffman block decompression failed"_view));
}

VALIDATION_TEST(CompressionTests, deflate_empty_input) {
  Storage::Bytes<64> encoded;
  U8 output = 0;
  const auto compressed = compress(""_view, encoded.get_access(), Deflate::Level::Default);

  // A valid zlib stream must still have a header and a footer.
  EXPECT(compressed.get_size() >= 6);

  EXPECT(matches_written(Inflation::inflate(compressed, Access::Bytes(output, 0)), 0));
}

VALIDATION_TEST(CompressionTests, deflate_single_byte) {
  constexpr Storage::Bytes<1> source_bytes = {{
    0x42,
  }};

  Storage::Bytes<64> encoded;
  const auto compressed = compress(source_bytes, encoded.get_access(), Deflate::Level::Default);
  EXPECT(compressed.get_size() > 0);

  Storage::Bytes<1> recovered;
  ASSERT(matches_written(
      Inflation::inflate(compressed, recovered.get_access()), recovered.get_size()));
  EXPECT_EQ(recovered.get_view().get_data()[0], U8(0x42));
}

VALIDATION_TEST(CompressionTests, roundtrip_short) {
  Storage::Bytes<64> encoded;
  const auto compressed = compress(hello_raw, encoded.get_access(), Deflate::Level::Default);
  ASSERT(compressed.get_size() > 0);

  Storage::Bytes<hello_raw.get_size()> recovered;
  ASSERT(matches_written(
      Inflation::inflate(compressed, recovered.get_access()), recovered.get_size()));
  EXPECT_HEX(recovered.get_view(), hello_raw.get_view());
}

VALIDATION_TEST(CompressionTests, roundtrip_binary) {
  // Every possible byte value prevents a text only round trip from masking signed conversion or
  // lookup table errors.
  Storage::Bytes<256> all_bytes;
  for (Count i = 0; i < 256; i++) {
    all_bytes[i] = U8(i);
  }

  Storage::Bytes<512> encoded;
  const auto compressed = compress(all_bytes, encoded.get_access(), Deflate::Level::Default);
  ASSERT(compressed.get_size() > 0);

  Storage::Bytes<256> recovered;
  ASSERT(matches_written(
      Inflation::inflate(compressed, recovered.get_access()), recovered.get_size()));
  EXPECT_HEX(recovered.get_view(), all_bytes.get_view());
}

VALIDATION_TEST(CompressionTests, valid_header) {
  Storage::Bytes<64> encoded;
  const auto compressed = compress(stored_raw, encoded.get_access(), Deflate::Level::Default);

  ASSERT(compressed.get_size() >= 6);
  EXPECT_EQ(U8(compressed[0] & 0x0F), U8(8));
  EXPECT_EQ((U32(compressed[0]) * 256 + compressed[1]) % 31, U32(0));
}

VALIDATION_TEST(CompressionTests, repeating_value) {
  constexpr Count source_size = 512;
  Storage::Bytes<source_size> source;
  for (Count i = 0; i < source_size; i++) {
    source[i] = U8(0xAA);
  }

  Storage::Bytes<1024> encoded;
  const auto compressed = compress(source, encoded.get_access(), Deflate::Level::Default);
  ASSERT(compressed.get_size() > 0);

  Storage::Bytes<source_size> recovered;
  ASSERT(matches_written(
      Inflation::inflate(compressed, recovered.get_access()), recovered.get_size()));
  EXPECT_HEX(recovered.get_view(), source.get_view());
}

VALIDATION_TEST(CompressionTests, roundtrip_large) {
  constexpr Count size = 8192;
  Storage::Bytes<size> large;
  for (Count i = 0; i < size; i++) {
    large[i] = U8((i * 31 + i / 128) & 0xFF);
  }

  Storage::Bytes<size + 16> encoded;
  const auto compressed = compress(large, encoded.get_access(), Deflate::Level::Best);
  ASSERT(compressed.get_size() > 0);

  Storage::Bytes<size> recovered;
  ASSERT(matches_written(
      Inflation::inflate(compressed, recovered.get_access()), recovered.get_size()));
  EXPECT_HEX(recovered.get_view(), large.get_view());
}

VALIDATION_TEST(CompressionTests, stored_boundary) {
  constexpr Count size = 65536;
  constexpr Count bound = size + 16;
  Thread::Bytes source;
  Thread::Bytes encoded;
  Thread::Bytes recovered;
  source.resize(size);

  auto output = encoded.forgetful_resize(bound);
  auto decoded = recovered.forgetful_resize(size);

  EXPECT(matches_written(Deflate::get_bound(size - 1), size + 10));
  EXPECT(matches_written(Deflate::get_bound(size), bound));
  const auto short_output = output.slice(0, bound - 1);
  EXPECT_NOT(Deflate::deflate(source.get_view(), short_output, Deflate::Level::None));
  const auto compressed = compress(source.get_view(), output, Deflate::Level::None);
  ASSERT_EQ(compressed.get_size(), bound);
  ASSERT(matches_written(Inflation::inflate(compressed, decoded), size));
  EXPECT_HEX(recovered.get_view(), source.get_view());
}

VALIDATION_TEST(CompressionTests, skewed_frequencies) {
  constexpr Count size = 50000;
  Thread::Bytes source = Thread::Bytes();

  auto input = source.forgetful_resize(size);
  Data::set(input.get_data(), U8(0), size);
  for (Count i = 1; i <= 200; i++) {
    input.get_data()[i * 249] = U8(i);
  }

  Thread::Bytes encoded;
  auto output = encoded.forgetful_resize(size + 16);

  const auto compressed = compress(source.get_view(), output, Deflate::Level::Default);
  ASSERT(compressed.get_size() > 0);

  Storage::Bytes<size> recovered;
  ASSERT(matches_written(
      Inflation::inflate(compressed, recovered.get_access()), recovered.get_size()));
  EXPECT_HEX(recovered.get_view(), source.get_view());
}
