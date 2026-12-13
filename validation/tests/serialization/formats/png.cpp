// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/formats/png.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/algorithm/search.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/system/filesystem/file.hpp"
#include "perimortem/system/filesystem/path.hpp"
#include "validation/tests/log.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Serialization;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Tests;
using namespace Toolchain::Validation;

static Harness SerializationPng = {
  .name = "Serialization::Formats::Png",
  .setup = Log::begin,
  .teardown = Log::end,
};

#if defined(TOOLCHAIN_LINUX) || defined(TOOLCHAIN_WINDOWS)

static auto read_fixture(View::Bytes path) -> Global::Bytes {
  Thread::Bytes text("[work]:/"_view);
  text.concat(path);

  const auto missing = []() -> Global::Bytes { return {}; };

  const auto read_path = [&](const Filesystem::Path<>& selected) -> Global::Bytes {
    Global::Bytes bytes;
    if (!Filesystem::File::read(selected, bytes)) {
      return {};
    }

    return bytes;
  };

  return Filesystem::Path<>::decode(text.get_view()).visit(read_path, missing);
}

VALIDATION_TEST(SerializationPng, red_1x1_dimensions) {
  auto source = read_fixture("validation/data/pngs/red_1x1.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);

  EXPECT_EQ(image.get_column_count(), U32(1));
  EXPECT_EQ(image.get_row_count(), U32(1));
  EXPECT_EQ(Formats::Rgba8::get_bit_depth(), U8(8));

  auto pixels = image.get_view().get_values();
  ASSERT_EQ(pixels.get_size(), Count(1));
  EXPECT_EQ(pixels.get_data()[0].red, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[0].green, U8(0x00));
  EXPECT_EQ(pixels.get_data()[0].blue, U8(0x00));
  EXPECT_EQ(pixels.get_data()[0].alpha, U8(0xFF));
}

VALIDATION_TEST(SerializationPng, checkerboard_2x2) {
  auto source = read_fixture("validation/data/pngs/checkerboard_2x2.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);
  auto pixels = image.get_view().get_values();

  ASSERT_EQ(pixels.get_size(), Count(4));
  EXPECT_EQ(pixels.get_data()[0].red, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[0].green, U8(0x00));
  EXPECT_EQ(pixels.get_data()[0].blue, U8(0x00));
  EXPECT_EQ(pixels.get_data()[0].alpha, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[1].red, U8(0x00));
  EXPECT_EQ(pixels.get_data()[1].green, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[1].blue, U8(0x00));
  EXPECT_EQ(pixels.get_data()[1].alpha, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[2].red, U8(0x00));
  EXPECT_EQ(pixels.get_data()[2].green, U8(0x00));
  EXPECT_EQ(pixels.get_data()[2].blue, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[2].alpha, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[3].red, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[3].green, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[3].blue, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[3].alpha, U8(0xFF));
}

VALIDATION_TEST(SerializationPng, unaligned_input) {
  auto source = read_fixture("validation/data/pngs/red_1x1.png"_view);
  ASSERT_NOT(source.is_empty());

  // A PNG can arrive as a slice of another byte buffer. Move this fixture by one byte so its header
  // and chunk integers cannot rely on native alignment. Sanitized builds must accept that input and
  // still decode the same pixel.
  Thread::Vector<U8> storage;
  storage.resize(source.get_size() + 1);
  Data::copy(storage.get_access().get_data() + 1, source.get_view().get_data(), source.get_size());

  const View::Bytes shifted(storage.get_access().get_data()[1], source.get_size());
  auto image = Formats::Png::decode(shifted);
  const auto pixels = image.get_view().get_values();

  ASSERT_EQ(pixels.get_size(), Count(1));
  EXPECT_EQ(pixels[0].red, U8(0xFF));
  EXPECT_EQ(pixels[0].green, U8(0));
  EXPECT_EQ(pixels[0].blue, U8(0));
  EXPECT_EQ(pixels[0].alpha, U8(0xFF));
}

VALIDATION_TEST(SerializationPng, decode_rgb_to_rgba) {
  auto source = read_fixture("validation/data/pngs/rgb_3x1.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);
  auto pixels = image.get_view().get_values();

  // RGB source: alpha must be synthesized as fully opaque.
  ASSERT_EQ(pixels.get_size(), Count(3));
  EXPECT_EQ(pixels.get_data()[0].red, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[0].alpha, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[1].green, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[1].alpha, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[2].blue, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[2].alpha, U8(0xFF));
}

VALIDATION_TEST(SerializationPng, gray_to_rgba) {
  auto source = read_fixture("validation/data/pngs/gray_2x2.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);
  auto pixels = image.get_view().get_values();

  // Greyscale source: gray value replicates to all three color channels.
  ASSERT_EQ(pixels.get_size(), Count(4));
  EXPECT_EQ(pixels.get_data()[0].red, U8(0x00));
  EXPECT_EQ(pixels.get_data()[0].green, U8(0x00));
  EXPECT_EQ(pixels.get_data()[0].blue, U8(0x00));
  EXPECT_EQ(pixels.get_data()[0].alpha, U8(0xFF));

  EXPECT_EQ(pixels.get_data()[1].red, U8(0x40));
  EXPECT_EQ(pixels.get_data()[1].green, U8(0x40));
  EXPECT_EQ(pixels.get_data()[1].blue, U8(0x40));
  EXPECT_EQ(pixels.get_data()[1].alpha, U8(0xFF));

  EXPECT_EQ(pixels.get_data()[2].red, U8(0x80));
  EXPECT_EQ(pixels.get_data()[2].green, U8(0x80));
  EXPECT_EQ(pixels.get_data()[2].blue, U8(0x80));
  EXPECT_EQ(pixels.get_data()[2].alpha, U8(0xFF));

  EXPECT_EQ(pixels.get_data()[3].red, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[3].green, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[3].blue, U8(0xFF));
  EXPECT_EQ(pixels.get_data()[3].alpha, U8(0xFF));
}

VALIDATION_TEST(SerializationPng, decode_gradient_4x4) {
  auto source = read_fixture("validation/data/pngs/gradient_4x4.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);
  auto pixels = image.get_view().get_values();

  ASSERT_EQ(pixels.get_size(), Count(16));
  EXPECT_EQ(pixels.get_data()[0].red, U8(0));
  EXPECT_EQ(pixels.get_data()[0].green, U8(0));
  EXPECT_EQ(pixels.get_data()[0].blue, U8(128));
  EXPECT_EQ(pixels.get_data()[15].red, U8(255));
  EXPECT_EQ(pixels.get_data()[15].green, U8(255));
  EXPECT_EQ(pixels.get_data()[15].blue, U8(128));
}

VALIDATION_TEST(SerializationPng, decode_pattern_8x1) {
  auto source = read_fixture("validation/data/pngs/pattern_8x1.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);
  auto pixels = image.get_view().get_values();

  ASSERT_EQ(pixels.get_size(), Count(8));
  EXPECT_EQ(pixels.get_data()[0].red, U8(100));
  EXPECT_EQ(pixels.get_data()[0].green, U8(200));
  EXPECT_EQ(pixels.get_data()[0].blue, U8(50));
  EXPECT_EQ(pixels.get_data()[0].alpha, U8(255));
  EXPECT_EQ(pixels.get_data()[4].red, U8(100));
  EXPECT_EQ(pixels.get_data()[4].green, U8(200));
}

#endif

VALIDATION_TEST(SerializationPng, decode_invalid) {
  constexpr Storage::Bytes<8> garbage = {{0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07}};

  auto image = Formats::Png::decode(garbage);
  EXPECT_EQ(image.get_column_count(), U32(0));
  EXPECT_EQ(image.get_row_count(), U32(0));
}

VALIDATION_TEST(SerializationPng, ihdr_length) {
  constexpr auto signature = "\x89PNG\r\n\x1a\n"_view;
  constexpr auto short_header =
      "\0\0\0\x0cIHDR\0\0\0\x01\0\0\0\x01\x08\x06\0\0\xc0\x2d\x97\xf5"_view;
  constexpr auto long_header =
      "\0\0\0\x0eIHDR\0\0\0\x01\0\0\0\x01\x08\x06\0\0\0\xff\x6b\x7b\x2e\x40"_view;
  constexpr auto tail =
      "\0\0\0\x0dIDAT\x78\x9c\x63\x60\x60\x60\x60\0\0\0\x05\0\x01"
      "\xa5\xf6\x45\x40\0\0\0\0IEND\xae\x42\x60\x82"_view;

  const auto expect_rejected = [&](View::Bytes header) {
    Thread::Bytes source(signature);
    source.concat(header);
    source.concat(tail);

    const Count requests = Allocator::Bibliotheca::check_out_requests();
    EXPECT(Formats::Png::decode(source.get_view()).is_empty());
    EXPECT_EQ(Allocator::Bibliotheca::check_out_requests(), requests);
    EXPECT(Log::error_contains("Png: IHDR must contain 13 bytes"_view));
  };

  expect_rejected(short_header);
  expect_rejected(long_header);
}

// The altered IHDR has a matching CRC so decoding reaches the extent check. It must reject the
// claimed storage before inflating the tiny source payload.

#if defined(TOOLCHAIN_LINUX) || defined(TOOLCHAIN_WINDOWS)

VALIDATION_TEST(SerializationPng, decoded_extent_overflow) {
  auto source = read_fixture("validation/data/pngs/red_1x1.png"_view);
  ASSERT_NOT(source.is_empty());

  ASSERT(source.get_size() >= 33);

  auto bytes = source.resize(source.get_size());
  for (Count index = 16; index < 24; index++) {
    bytes.get_data()[index] = 0xFF;
  }

  bytes.get_data()[29] = 0xD2;
  bytes.get_data()[30] = 0xF6;
  bytes.get_data()[31] = 0x2E;
  bytes.get_data()[32] = 0x3E;

  auto decoded = Formats::Png::decode(source.get_view());
  EXPECT(decoded.is_empty());
  EXPECT(Log::error_contains("Png: Decoded extent exceeds address space"_view));
}

#endif

VALIDATION_TEST(SerializationPng, decoded_extent_limit) {
  constexpr auto prefix = "\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR"_view;
  constexpr auto suffix =
      "\x00\x00\x00\x0dIDAT\x78\x9c\x63\x60\x60\x60\x60\x00\x00\x00\x05\x00\x01"
      "\xa5\xf6\x45\x40\x00\x00\x00\x00IEND\xae\x42\x60\x82"_view;

  // The RGBA image fits exactly before the row filter bytes are counted. The greyscale stream fits
  // before converting the pixels to RGBA.
  constexpr auto scanlines = sizeof(CppSize) == 4
                                 ? "\x10\0\0\0\0\0\0\x02\x08\x06\0\0\0\xc2\x44\x7b\xc3"_view
                                 : "\x40\0\0\0\0\0\0\x08\x08\x06\0\0\0\x6a\x55\x6f\xd4"_view;
  constexpr auto pixels = sizeof(CppSize) == 4
                              ? "\x10\0\0\0\0\0\0\x03\x08\0\0\0\0\x2c\x73\xf7\xba"_view
                              : "\x40\0\0\0\0\0\0\x09\x08\0\0\0\0\x84\x62\xe3\xad"_view;
  const auto expect_rejected = [&](View::Bytes header) {
    Thread::Bytes source(prefix);
    source.concat(header);
    source.concat(suffix);

    EXPECT(Formats::Png::decode(source.get_view()).is_empty());
    EXPECT(Log::error_contains("Png: Decoded extent exceeds allocator limit"_view));
  };

  expect_rejected(scanlines);
  expect_rejected(pixels);
}

VALIDATION_TEST(SerializationPng, split_idat) {
  // The first two zlib header bytes are separated by an empty IDAT chunk.
  constexpr auto source =
      "\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR\0\0\0\x01\0\0\0\x01"
      "\x08\x06\0\0\0\x1f\x15\xc4\x89"
      "\0\0\0\x01IDAT\x78\x76\xe6\x84\xe6"
      "\0\0\0\0IDAT\x35\xaf\x06\x1e"
      "\0\0\0\x08IDAT\x01\x01\x05\x00\xfa\xff\x00\x12\x70\xa2\x74\x78"
      "\0\0\0\x07IDAT\x34\x56\x78\x02\x0d\x01\x15\xd0\x18\x94\xf3"
      "\0\0\0\0IEND\xae\x42\x60\x82"_view;

  const auto image = Formats::Png::decode(source);
  const auto pixels = image.get_view().get_values();
  ASSERT_EQ(pixels.get_size(), Count(1));
  EXPECT_EQ(pixels.get_data()[0].red, U8(0x12));
  EXPECT_EQ(pixels.get_data()[0].green, U8(0x34));
  EXPECT_EQ(pixels.get_data()[0].blue, U8(0x56));
  EXPECT_EQ(pixels.get_data()[0].alpha, U8(0x78));

#ifndef NDEBUG

  Thread::Bytes corrupted(source);
  const auto corrupt = [&](Access::Bytes bytes) {
    bytes.get_data()[source.get_size() - 13] ^= U8(1);
  };

  const auto missing = [&] { EXPECT(false); };

  corrupted.get_access().visit(corrupt, missing);

  const Count requests = Allocator::Bibliotheca::check_out_requests();
  EXPECT(Formats::Png::decode(corrupted.get_view()).is_empty());
  EXPECT_EQ(Allocator::Bibliotheca::check_out_requests(), requests);
  EXPECT(Log::error_contains("Png: CRC-32 mismatch for chunk 'IDAT'"_view));

#endif
}

VALIDATION_TEST(SerializationPng, scanline_size) {
  constexpr auto header =
      "\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR\0\0\0\x01\0\0\0\x01"
      "\x08\x06\0\0\0\x1f\x15\xc4\x89"_view;
  constexpr auto end = "\0\0\0\0IEND\xae\x42\x60\x82"_view;

  // A 1 by 1 RGBA row needs five bytes. Each payload emits six, using a stored block, a fixed
  // Huffman match, or fixed Huffman literals.
  constexpr auto stored =
      "\0\0\0\x11IDAT\x78\x01\x01\x06\x00\xf9\xff\0\0\0\0\0\0\0\x06\0\x01"
      "\xac\xd4\x55\xfa"_view;
  constexpr auto fixed_match =
      "\0\0\0\x0bIDAT\x78\x9c\x63\x60\x00\x01\x00\x00\x06\x00\x01\xfe\x8c\x67\xc8"_view;
  constexpr auto fixed_literals =
      "\0\0\0\x0eIDAT\x78\x9c\x63\x60\x64\x62\x66\x61\x05\x00\x00\x29\x00\x10"
      "\x3c\xeb\xa3\xb9"_view;
  constexpr auto short_row =
      "\0\0\0\x0cIDAT\x78\x9c\x63\x60\x60\x60\x00\x00\x00\x04\x00\x01\xf6\x17\x38\x55"_view;
  constexpr auto fixed_failure = "Compression: fixed Huffman block decompression failed"_view;

  const auto expect_rejected = [&](View::Bytes chunk, View::Bytes failure) {
    Thread::Bytes source(header);
    source.concat(chunk);
    source.concat(end);

    EXPECT(Formats::Png::decode(source.get_view()).is_empty());
    EXPECT(Log::error_contains(failure));
  };

  expect_rejected(stored, "Compression: stored block decompression failed"_view);
  expect_rejected(fixed_match, fixed_failure);
  expect_rejected(fixed_literals, fixed_failure);
  expect_rejected(short_row, "Png: Decompressed size 4 is smaller than required 5"_view);
}

VALIDATION_TEST(SerializationPng, roundtrip_1x1) {
  Thread::Vector<Formats::Rgba8> source_pixels;
  source_pixels.insert(Formats::Rgba8::from_rgba(0x12, 0x34, 0x56, 0x78));

  auto source_image = Matrix<Formats::Rgba8>::create(
      Math::Domain<2>(Math::Size<U32, 2>({{1, 1}})), source_pixels.get_view());

  auto encoded = Formats::Png::encode(source_image);
  ASSERT(encoded.get_size() > 0);

  auto decoded = Formats::Png::decode(encoded.get_view());
  EXPECT_EQ(decoded.get_column_count(), U32(1));
  EXPECT_EQ(decoded.get_row_count(), U32(1));

  auto decoded_pixels = decoded.get_view().get_values();
  ASSERT_EQ(decoded_pixels.get_size(), Count(1));
  EXPECT_EQ(decoded_pixels.get_data()[0].red, U8(0x12));
  EXPECT_EQ(decoded_pixels.get_data()[0].green, U8(0x34));
  EXPECT_EQ(decoded_pixels.get_data()[0].blue, U8(0x56));
  EXPECT_EQ(decoded_pixels.get_data()[0].alpha, U8(0x78));
}

VALIDATION_TEST(SerializationPng, encode_borrowed_matrix) {
  const Formats::Rgba8 pixels[] = {
    Formats::Rgba8::from_rgba(1, 2, 3, 4),
    Formats::Rgba8::from_rgba(5, 6, 7, 8),
  };

  View::Matrix<Formats::Rgba8, 2> image(
      Math::Size<U32, 2>({{2, 1}}), View::Vector<Formats::Rgba8>(pixels));

  auto encoded = Formats::Png::encode(image);
  ASSERT_NOT(encoded.is_empty());

  auto decoded = Formats::Png::decode(encoded);
  auto decoded_pixels = decoded.get_view().get_values();
  ASSERT_EQ(decoded_pixels.get_size(), Count(2));
  EXPECT_EQ(decoded_pixels[0].red, U8(1));
  EXPECT_EQ(decoded_pixels[0].alpha, U8(4));
  EXPECT_EQ(decoded_pixels[1].red, U8(5));
  EXPECT_EQ(decoded_pixels[1].alpha, U8(8));
}

VALIDATION_TEST(SerializationPng, roundtrip_checker) {
  Thread::Vector<Formats::Rgba8> source_pixels;
  source_pixels.insert(Formats::Rgba8::from_rgba(0xFF, 0x00, 0x00, 0xFF));
  source_pixels.insert(Formats::Rgba8::from_rgba(0x00, 0xFF, 0x00, 0xFF));
  source_pixels.insert(Formats::Rgba8::from_rgba(0x00, 0x00, 0xFF, 0xFF));
  source_pixels.insert(Formats::Rgba8::from_rgba(0xFF, 0xFF, 0xFF, 0xFF));

  auto source_image = Matrix<Formats::Rgba8>::create(
      Math::Domain<2>(Math::Size<U32, 2>({{2, 2}})), source_pixels.get_view());

  auto encoded = Formats::Png::encode(source_image);
  ASSERT(encoded.get_size() > 0);

  auto decoded = Formats::Png::decode(encoded.get_view());
  EXPECT_EQ(decoded.get_column_count(), U32(2));
  EXPECT_EQ(decoded.get_row_count(), U32(2));

  auto decoded_pixels = decoded.get_view().get_values();
  ASSERT_EQ(decoded_pixels.get_size(), Count(4));
  EXPECT_EQ(decoded_pixels.get_data()[0].red, U8(0xFF));
  EXPECT_EQ(decoded_pixels.get_data()[1].green, U8(0xFF));
  EXPECT_EQ(decoded_pixels.get_data()[2].blue, U8(0xFF));
  EXPECT_EQ(decoded_pixels.get_data()[3].red, U8(0xFF));
}

VALIDATION_TEST(SerializationPng, roundtrip_64x64) {
  constexpr Count width = 1 << 6;
  constexpr Count height = 1 << 6;
  Thread::Vector<Formats::Rgba8> source_pixels;
  source_pixels.resize(width * height);
  for (Count row = 0; row < height; row++) {
    for (Count col = 0; col < width; col++) {
      source_pixels.get_access().get_data()[row * width + col] =
          Formats::Rgba8::from_rgba(U8(col * 8), U8(row * 8), U8(128), U8(255));
    }
  }

  auto source_image = Matrix<Formats::Rgba8>::create(
      Math::Domain<2>(Math::Size<U32, 2>({{width, height}})), source_pixels.get_view());

  auto encoded = Formats::Png::encode(source_image);
  ASSERT(encoded.get_size() > 0);

  auto decoded = Formats::Png::decode(encoded.get_view());
  auto source_view = source_image.get_view().get_values();
  auto decoded_pixels = decoded.get_view().get_values();
  const auto* source_data = source_view.get_data();
  const auto* decoded_data = decoded_pixels.get_data();
  ASSERT_EQ(decoded_pixels.get_size(), Count(width * height));
  for (Count pixel_index = 0; pixel_index < width * height; pixel_index++) {
    EXPECT_EQ(decoded_data[pixel_index].red, source_data[pixel_index].red);
    EXPECT_EQ(decoded_data[pixel_index].green, source_data[pixel_index].green);
    EXPECT_EQ(decoded_data[pixel_index].blue, source_data[pixel_index].blue);
    EXPECT_EQ(decoded_data[pixel_index].alpha, source_data[pixel_index].alpha);
  }
}

VALIDATION_TEST(SerializationPng, empty_image) {
  auto encoded = Formats::Png::encode(Matrix<Formats::Rgba8>());
  EXPECT(encoded.is_empty());
}

#if defined(TOOLCHAIN_LINUX) || defined(TOOLCHAIN_WINDOWS)

VALIDATION_TEST(SerializationPng, chunk_header_trunc) {
  // A complete IHDR followed by a partial chunk header must fail before the decoder reads the
  // missing length and type bytes.
  auto source = read_fixture("validation/data/pngs/error_truncated_header.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);

  EXPECT_EQ(image.get_column_count(), 0);
  EXPECT(Log::error_contains("Png: Chunk at offset 33 truncated before header end"_view));
}

VALIDATION_TEST(SerializationPng, chunk_length_overrun) {
  auto source = read_fixture("validation/data/pngs/error_overrun.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);

  EXPECT_EQ(image.get_column_count(), 0);
  EXPECT(
      Log::error_contains(
          "Png: Chunk at offset 33 with length 100 extends past end of stream"_view));
}

VALIDATION_TEST(SerializationPng, roundtrip_mandelbrot) {
  const auto source = read_fixture("validation/data/pngs/mandelbrot_1920x1080.png"_view);
  ASSERT_NOT(source.is_empty());

  const auto image = Formats::Png::decode(source.get_view());
  ASSERT_NOT(image.is_empty());

  const auto encoded = Formats::Png::encode(image.get_view());
  ASSERT_NOT(encoded.is_empty());

  const auto decoded = Formats::Png::decode(encoded.get_view());
  ASSERT_EQ(decoded.get_column_count(), image.get_column_count());
  ASSERT_EQ(decoded.get_row_count(), image.get_row_count());

  const auto expected = image.get_view().get_values();
  const auto actual = decoded.get_view().get_values();
  const Count size = expected.get_size() * sizeof(Formats::Rgba8);
  const View::Bytes expected_bytes(Data::cast<const U8>(expected.get_data())[0], size);
  const View::Bytes actual_bytes(Data::cast<const U8>(actual.get_data())[0], size);
  EXPECT_HEX(actual_bytes, expected_bytes);
}

VALIDATION_TEST(SerializationPng, roundtrip_icon) {
  auto source = read_fixture("validation/data/pngs/perimortem_icon.png"_view);
  ASSERT_NOT(source.is_empty());

  auto original = Formats::Png::decode(source);
  ASSERT_EQ(original.get_column_count(), 128);
  ASSERT_EQ(original.get_row_count(), 128);

  auto original_pixels = original.get_view().get_values();
  ASSERT_EQ(original_pixels.get_size(), Count(128 * 128));

  auto encoded = Formats::Png::encode(original);
  ASSERT(encoded.get_size() > 0);

  auto decoded = Formats::Png::decode(encoded.get_view());
  ASSERT_EQ(decoded.get_column_count(), 128);
  ASSERT_EQ(decoded.get_row_count(), 128);

  auto decoded_pixels = decoded.get_view().get_values();
  const auto* decoded_data = decoded_pixels.get_data();
  const auto* original_data = original_pixels.get_data();
  ASSERT_EQ(decoded_pixels.get_size(), Count(128 * 128));
  for (Count i = 0; i < decoded_pixels.get_size(); i++) {
    EXPECT_EQ(decoded_data[i].red, original_data[i].red);
    EXPECT_EQ(decoded_data[i].green, original_data[i].green);
    EXPECT_EQ(decoded_data[i].blue, original_data[i].blue);
    EXPECT_EQ(decoded_data[i].alpha, original_data[i].alpha);
  }
}

#ifndef NDEBUG

VALIDATION_TEST(SerializationPng, crc_mismatch) {
  // PNG with corrupted chunk CRC should log the chunk type and offset so the caller can identify
  // which chunk was damaged.
  auto source = read_fixture("validation/data/pngs/error_crc_mismatch.png"_view);
  ASSERT_NOT(source.is_empty());

  auto image = Formats::Png::decode(source);

  EXPECT_EQ(image.get_column_count(), 0);
  EXPECT(Log::error_contains("Png: CRC-32 mismatch for chunk 'IHDR' at offset 8"_view));
}

#endif

#endif
