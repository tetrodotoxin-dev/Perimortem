// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/encodings/utf8.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;
using namespace Toolchain::Validation;

static Harness SerializationUtf8 = {
  .name = "Serialization::Encodings::Utf8",
};

static_assert(!__is_constructible(Encodings::Utf8));
static_assert(Encodings::Utf8::decode("ASCII"_view));
static_assert(Encodings::Utf8::decode("\xF0\x9F\x90\xA1"_view));
static_assert(!Encodings::Utf8::decode("\xED\xA0\x80"_view));

// Independent encoded fixtures cover all scalar widths, embedded zero, a BOM
// and the maximum scalar without deriving expected output from the codec.
static constexpr U8 utf8_bytes[] = {'A',  0,    0xC2, 0xA2, 0xE2, 0x82,
                                    0xAC, 0xF0, 0x9F, 0x90, 0xA1, 0xEF,
                                    0xBB, 0xBF, 0xF4, 0x8F, 0xBF, 0xBF};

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
    EXPECT_EQ(text.get_view().get_data(), nullptr);
    EXPECT(text.to_utf16(arena).is_empty());
  };

  const auto failed = [&] { EXPECT(False); };
  Encodings::Utf8::decode({}).visit(inspect, failed);
  Encodings::Utf8::from_utf16(arena, {}).visit(inspect, failed);
}

VALIDATION_TEST(SerializationUtf8, utf16) {
  Allocator::Arena arena;
  View::Vector<U16> encoded;
  const auto convert = [&](const Encodings::Utf8& text) {
    encoded = text.to_utf16(arena);
  };

  const auto failed = [&] { EXPECT(False); };
  Encodings::Utf8::decode(View::Bytes(utf8_bytes)).visit(convert, failed);
  ASSERT_EQ(encoded.get_size(), Count(9));
  for (Count index = 0; index < encoded.get_size(); ++index) {
    EXPECT_EQ(encoded[index], utf16_units[index]);
  }

  EXPECT_EQ(encoded.get_data()[encoded.get_size()], U16(0));
}

VALIDATION_TEST(SerializationUtf8, utf8) {
  Allocator::Arena arena;
  View::Bytes decoded;
  const auto retain = [&](const Encodings::Utf8& text) {
    decoded = text.get_view();
    EXPECT_EQ(text.get_size(), Count(7));
  };

  const auto failed = [&] { EXPECT(False); };
  Encodings::Utf8::from_utf16(arena, View::Vector<U16>(utf16_units))
      .visit(retain, failed);
  ASSERT_EQ(decoded.get_size(), Count(sizeof(utf8_bytes)));
  EXPECT_EQ(decoded, View::Bytes(utf8_bytes));
  EXPECT_EQ(decoded.get_data()[decoded.get_size()], U8(0));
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
  constexpr U16 invalid[][2] = {
    {0xD800, 0}, {0xDC00, 0}, {0xD800, 'A'}, {'A', 0xD800}};

  constexpr Count sizes[] = {1, 1, 2, 2};
  Allocator::Arena arena;
  for (Count index = 0; index < 4; ++index) {
    const View::Vector<U16> source(invalid[index][0], sizes[index]);
    EXPECT_NOT(Encodings::Utf8::from_utf16(arena, source));
  }
}
