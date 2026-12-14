// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/encodings/utf8.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/view/null_terminated.hpp"
#include "validation/tests/serialization/codecs_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;
using namespace Toolchain::Validation;

static Harness SerializationUtf8 = {
  .name = "Serialization::Encodings::Utf8",
};

VALIDATION_TEST(SerializationUtf8, c_abi) {
  EXPECT_EQ(perimortem_validation_utf8(), U32(0));
}

static_assert(!__is_constructible(Encodings::Utf8));
static_assert(Encodings::Utf8::decode("ASCII"_view));
static_assert(Encodings::Utf8::decode("\xF0\x9F\x90\xA1"_view));
static_assert(!Encodings::Utf8::decode("\xED\xA0\x80"_view));
static_assert(sizeof(Encodings::Utf8) == sizeof(View::Bytes));
static_assert(""_utf8.is_empty());
static_assert("ASCII"_utf8.get_size() == 5);
static_assert("🐡"_utf8.get_size() == 1);
static_assert("🐡"_utf8.get_view() == "\xF0\x9F\x90\xA1"_view);
static_assert("A\0\xC2\xA2\xE2\x82\xAC\xF0\x9F\x90\xA1"_utf8.get_size() == 5);
static_assert("\xF4\x8F\xBF\xBF"_utf8.get_size() == 1);

VALIDATION_TEST(SerializationUtf8, literal) {
  const auto text = "A\0¢€🐡"_utf8;
  EXPECT_EQ(text.get_view(), "A\0\xC2\xA2\xE2\x82\xAC\xF0\x9F\x90\xA1"_view);
  EXPECT_EQ(text.get_size(), Count(5));
  EXPECT_EQ(text.get_view().get_size(), Count(11));
}

// Independent encoded fixtures cover all scalar widths, embedded zero, a BOM and the maximum scalar
// without deriving expected output from the codec.
static constexpr U8 utf8_bytes[] = {'A',  0,    0xC2, 0xA2, 0xE2, 0x82, 0xAC, 0xF0, 0x9F,
                                    0x90, 0xA1, 0xEF, 0xBB, 0xBF, 0xF4, 0x8F, 0xBF, 0xBF};

static constexpr U16 utf16_units[] = {'A',    0,      0x00A2, 0x20AC, 0xD83D,
                                      0xDC21, 0xFEFF, 0xDBFF, 0xDFFF};

VALIDATION_TEST(SerializationUtf8, view) {
  const View::Bytes bytes(utf8_bytes);
  const auto inspect = [&](const Encodings::Utf8& text) {
    EXPECT_EQ(text.get_view().get_data(), bytes.get_data());
    EXPECT_EQ(text.get_size(), Count(7));
    EXPECT_EQ(text.get_view(), bytes);
    EXPECT_NOT(text.is_empty());
  };

  const auto failed = [&] { EXPECT(False); };

  Encodings::Utf8::decode(bytes).visit(inspect, failed);
}

VALIDATION_TEST(SerializationUtf8, empty) {
  Allocator::Arena arena;
  const auto inspect = [&](const Encodings::Utf8& text) {
    EXPECT(text.is_empty());
    EXPECT_EQ(text.get_size(), Count(0));
    EXPECT(text.get_view().get_data() != nullptr);
    EXPECT(text.to_utf16(arena).is_empty());
  };

  const auto failed = [&] { EXPECT(False); };

  Encodings::Utf8::decode({}).visit(inspect, failed);

  const auto conversion_failed = [&](Encodings::Utf8::Failure) { EXPECT(False); };

  U8 output = 0;
  Encodings::Utf8::from_utf16({}, Access::Bytes(output, 0)).visit(inspect, conversion_failed);
}

VALIDATION_TEST(SerializationUtf8, utf16) {
  Allocator::Arena arena;
  View::Vector<U16> encoded;
  const auto convert = [&](const Encodings::Utf8& text) { encoded = text.to_utf16(arena); };

  const auto failed = [&] { EXPECT(False); };

  Encodings::Utf8::decode(View::Bytes(utf8_bytes)).visit(convert, failed);
  ASSERT_EQ(encoded.get_size(), Count(9));
  for (Count index = 0; index < encoded.get_size(); ++index) {
    EXPECT_EQ(encoded[index], utf16_units[index]);
  }

  EXPECT_EQ(encoded.get_data()[encoded.get_size()], U16(0));
}

VALIDATION_TEST(SerializationUtf8, utf8) {
  U8 destination[sizeof(utf8_bytes) + 1] = {};

  destination[sizeof(utf8_bytes)] = 0xA5;

  View::Bytes decoded;
  const auto retain = [&](const Encodings::Utf8& text) {
    decoded = text.get_view();
    EXPECT_EQ(text.get_size(), Count(7));
    EXPECT_EQ(decoded.get_data(), destination);
  };

  const auto failed = [&](Encodings::Utf8::Failure) { EXPECT(False); };

  const View::Vector<U16> source(utf16_units);
  Encodings::Utf8::from_utf16(source, Access::Bytes(destination)).visit(retain, failed);
  ASSERT_EQ(decoded.get_size(), Count(sizeof(utf8_bytes)));
  EXPECT_EQ(decoded, View::Bytes(utf8_bytes));
  EXPECT_EQ(destination[sizeof(utf8_bytes)], U8(0xA5));

  const auto inspect_size = [&](Count size) { EXPECT_EQ(size, Count(sizeof(utf8_bytes))); };

  const auto invalid_size = [&] { EXPECT(False); };

  Encodings::Utf8::utf8_size(source).visit(inspect_size, invalid_size);
}

VALIDATION_TEST(SerializationUtf8, invalid_utf8) {
  constexpr View::Bytes invalid[] = {
    "\x80"_view,
    "\xC0\xAF"_view,
    "\xE0\x9F\x80"_view,
    "\xE2\x28\xA1"_view,
    "\xE2\x82\x20"_view,
    "\xED\xA0\x80"_view,
    "\xF0\x8F\xBF\xBF"_view,
    "\xF4\x90\x80\x80"_view,
    "\xF5\x80\x80\x80"_view,
    "\xF0\x9F\x90"_view};

  for (const auto bytes : invalid) {
    EXPECT_NOT(Encodings::Utf8::decode(bytes));
  }
}

VALIDATION_TEST(SerializationUtf8, invalid_utf16) {
  constexpr U16 invalid[][2] = {{0xD800, 0}, {0xDC00, 0}, {0xD800, 'A'}, {'A', 0xD800}};

  constexpr Count sizes[] = {1, 1, 2, 2};

  U8 destination[8] = {0xA5};

  const auto unexpected = [&](const Encodings::Utf8&) { EXPECT(False); };

  const auto rejected = [&](Encodings::Utf8::Failure failure) {
    EXPECT_EQ(failure, Encodings::Utf8::Failure::InvalidUtf16);
  };

  for (Count index = 0; index < 4; ++index) {
    const View::Vector<U16> source(invalid[index][0], sizes[index]);
    EXPECT_NOT(Encodings::Utf8::utf8_size(source));
    Encodings::Utf8::from_utf16(source, Access::Bytes(destination)).visit(unexpected, rejected);
    EXPECT_EQ(destination[0], U8(0xA5));
  }
}

VALIDATION_TEST(SerializationUtf8, capacity) {
  U8 destination[2] = {0xA5, 0xA5};

  const auto unexpected = [&](const Encodings::Utf8&) { EXPECT(False); };

  const auto rejected = [&](Encodings::Utf8::Failure failure) {
    EXPECT_EQ(failure, Encodings::Utf8::Failure::InsufficientCapacity);
  };

  Encodings::Utf8::from_utf16(View::Vector<U16>(utf16_units), Access::Bytes(destination))
      .visit(unexpected, rejected);
  EXPECT_EQ(destination[0], U8(0xA5));
  EXPECT_EQ(destination[1], U8(0xA5));
}
