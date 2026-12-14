// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/reader/textual.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/textual.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;

static Harness CoreTextualReader = {
  .name = "Core::Reader::Textual",
};

template <typename value_type, typename expected_type>
static auto expect_read(
    Storage::Option<value_type> actual,
    expected_type expected,
    Test::TestResult& result) -> void {
  const auto selected = [&](value_type value) { EXPECT_EQ(value, value_type(expected)); };

  const auto missing = [&] { EXPECT(False); };

  actual.visit(selected, missing);
}

VALIDATION_TEST(CoreTextualReader, integers) {
  Reader::Textual reader("-1234 5678 -99999 100000 -1234567890123 9876543210"_view);

  EXPECT(reader.has_content());
  expect_read(reader.read_signed(), S64(-1234), result);
  expect_read(reader.read_signed(), S64(5678), result);
  expect_read(reader.read_signed(), S64(-99999), result);
  expect_read(reader.read_signed(), S64(100000), result);
  expect_read(reader.read_signed(), S64(-1234567890123LL), result);
  expect_read(reader.read_signed(), S64(9876543210ULL), result);
  EXPECT_EQ(reader.get_location(), reader.get_size());
}

VALIDATION_TEST(CoreTextualReader, integer_radix_limits) {
  Reader::Textual unsigned_maximum("18446744073709551615"_view);
  expect_read(unsigned_maximum.read_unsigned(), U64(-1), result);
  EXPECT_EQ(unsigned_maximum.get_location(), unsigned_maximum.get_size());

  Reader::Textual signed_limits("-9223372036854775808 9223372036854775807"_view);
  expect_read(signed_limits.read_signed(), S64(-9223372036854775807LL - 1), result);
  expect_read(signed_limits.read_signed(), S64(9223372036854775807LL), result);
  EXPECT_EQ(signed_limits.get_location(), signed_limits.get_size());

  Reader::Textual hexadecimal("FFFFFFFFFFFFFFFF"_view);
  expect_read(hexadecimal.read_unsigned(16), U64(-1), result);
  EXPECT_EQ(hexadecimal.get_location(), hexadecimal.get_size());

  Reader::Textual unsigned_overflow("18446744073709551616"_view);
  EXPECT_NOT(unsigned_overflow.read_unsigned());
  EXPECT_EQ(unsigned_overflow.get_location(), 0);

  Reader::Textual positive_overflow("9223372036854775808"_view);
  EXPECT_NOT(positive_overflow.read_signed());
  EXPECT_EQ(positive_overflow.get_location(), 0);

  Reader::Textual negative_overflow("-9223372036854775809"_view);
  EXPECT_NOT(negative_overflow.read_signed());
  EXPECT_EQ(negative_overflow.get_location(), 0);

  Reader::Textual hexadecimal_overflow("10000000000000000"_view);
  EXPECT_NOT(hexadecimal_overflow.read_unsigned(16));
  EXPECT_EQ(hexadecimal_overflow.get_location(), 0);

  Reader::Textual invalid_radix("10"_view);
  EXPECT_NOT(invalid_radix.read_unsigned(1));
  EXPECT_EQ(invalid_radix.get_location(), 0);
}

VALIDATION_TEST(CoreTextualReader, radix_prefix) {
  Reader::Textual reader("1012"_view);

  expect_read(reader.read_unsigned(2), U64(5), result);
  EXPECT_EQ(reader.get_location(), 3);
  expect_read(reader.read_byte(), U8('2'), result);
}

VALIDATION_TEST(CoreTextualReader, integers_and_text) {
  Reader::Textual reader("count: 412010 items"_view);

  expect_read(reader.read_byte(), U8('c'), result);
  reader.read_byte();  // 'o'
  reader.read_byte();  // 'u'
  reader.read_byte();  // 'n'
  expect_read(reader.read_byte(), U8('t'), result);
  reader.read_byte();  // ':'
  expect_read(reader.read_unsigned(), U64(412010), result);
  EXPECT(reader.has_content());
}

VALIDATION_TEST(CoreTextualReader, boolean) {
  // C++ native bool narrows to int and prints as 1/0 so make sure we test for that for ABI reasons,
  // and use Bool (proper ABI) for "true"/"false".
  Reader::Textual reader("10truefalseTrueFalse"_view);

  expect_read(reader.read_byte(), U8('1'), result);
  expect_read(reader.read_byte(), U8('0'), result);
  expect_read(reader.read_flag(), True, result);
  expect_read(reader.read_flag(), False, result);
  expect_read(reader.read_flag(), True, result);
  expect_read(reader.read_flag(), False, result);
  EXPECT_NOT(reader.has_content());
}

VALIDATION_TEST(CoreTextualReader, floats) {
  Reader::Textual reader("12.5 -1.5 2.512 0.0 -0.5"_view);

  expect_read(reader.read_r64(), R64(12.5), result);
  expect_read(reader.read_r64(), R64(-1.5), result);
  expect_read(reader.read_r32(), R32(2.512f), result);
  expect_read(reader.read_r64(), R64(0.0), result);
  expect_read(reader.read_r64(), R64(-0.5), result);
  EXPECT_EQ(reader.get_location(), reader.get_size());
  EXPECT_NOT(reader.has_content());
}

VALIDATION_TEST(CoreTextualReader, real_limits) {
  constexpr auto wide_text = "999999999999999999999999999999999999999.0"_view;
  Reader::Textual wide(wide_text);
  const auto wide_value = wide.read_r64();
  const auto above_limit = [](R64 value) { return Bool(value > R64(1e38)); };

  const auto missing = [] { return False; };

  EXPECT(wide_value.visit(above_limit, missing));
  EXPECT_EQ(wide.get_location(), wide.get_size());

  Reader::Textual wide_32(wide_text);
  EXPECT_NOT(wide_32.read_r32());
  EXPECT_EQ(wide_32.get_location(), 0);

  constexpr auto tiny_text = "0.000000000000000000000000000000000000000000000000001"_view;
  Reader::Textual tiny(tiny_text);
  const auto tiny_value = tiny.read_r64();
  const auto positive = [](R64 value) { return Bool(value > 0); };

  EXPECT(tiny_value.visit(positive, missing));
  EXPECT_EQ(tiny.get_location(), tiny.get_size());

  Reader::Textual tiny_32(tiny_text);
  EXPECT_NOT(tiny_32.read_r32());
  EXPECT_EQ(tiny_32.get_location(), 0);

  Reader::Textual overflow(
      "9999999999999999999999999999999999999999999999999999999999999999"
      "9999999999999999999999999999999999999999999999999999999999999999"
      "9999999999999999999999999999999999999999999999999999999999999999"
      "9999999999999999999999999999999999999999999999999999999999999999"
      "9999999999999999999999999999999999999999999999999999999999999999.0"_view);
  EXPECT_NOT(overflow.read_r64());
  EXPECT_EQ(overflow.get_location(), 0);
}

VALIDATION_TEST(CoreTextualReader, prevent_overflow) {
  Reader::Textual reader("Hello"_view);
  for (Count i = 0; i < 5; i++) {
    reader.read_byte();
  }

  EXPECT_NOT(reader.has_content());

  EXPECT_NOT(reader.read_byte());
  EXPECT_EQ(reader.get_location(), reader.get_size());
  EXPECT_NOT(reader.has_content());
}

VALIDATION_TEST(CoreTextualReader, invalid_bool) {
  Reader::Textual reader("badflag"_view);
  EXPECT_NOT(reader.read_flag());
  EXPECT_EQ(reader.get_location(), 0);
  expect_read(reader.read_byte(), U8('b'), result);
}

VALIDATION_TEST(CoreTextualReader, just_whitespace) {
  Reader::Textual reader("      "_view);

  reader.read_byte();
  EXPECT(reader.has_content());
  reader.reset();
  EXPECT_NOT(reader.read_signed());
  EXPECT_EQ(reader.get_location(), 0);
  reader.reset();
  EXPECT_NOT(reader.read_unsigned());
  EXPECT_EQ(reader.get_location(), 0);
  reader.reset();
  EXPECT_NOT(reader.read_r32());
  EXPECT_EQ(reader.get_location(), 0);
  reader.reset();
  EXPECT_NOT(reader.read_r64());
  EXPECT_EQ(reader.get_location(), 0);
}

VALIDATION_TEST(CoreTextualReader, set_location) {
  Reader::Textual reader("42 99"_view);

  expect_read(reader.read_signed(), 42, result);
  EXPECT(reader.has_content());
  expect_read(reader.read_unsigned(), 99, result);
  EXPECT_NOT(reader.has_content());

  reader.set_location(0);
  EXPECT(reader.has_content());
  expect_read(reader.read_unsigned(), 42, result);
  EXPECT(reader.has_content());
  expect_read(reader.read_signed(), 99, result);
  EXPECT_NOT(reader.has_content());

  const Count past_end = reader.get_size() + 1;
  reader.set_location(past_end);
  EXPECT_NOT(reader.read_unsigned());
  EXPECT_EQ(reader.get_location(), past_end);

  reader.set_location(reader.get_size());
  EXPECT_EQ(reader.get_location(), reader.get_size());
  EXPECT_NOT(reader.has_content());
}

VALIDATION_TEST(CoreTextualReader, multiple_readers) {
  // Sharing source storage does not share cursor or validity state. Advancing either reader
  // therefore leaves the other reader at its previous location.
  View::Bytes source = "a12 true"_view;
  Reader::Textual readers[] = {Reader::Textual(source), Reader::Textual(source)};

  expect_read(readers[0].read_byte(), U8('a'), result);
  expect_read(readers[1].read_byte(), U8('a'), result);
  EXPECT_EQ(readers[0].get_location(), 1);
  EXPECT_EQ(readers[1].get_location(), 1);

  expect_read(readers[0].read_signed(), 12, result);
  expect_read(readers[0].read_flag(), True, result);

  EXPECT_NOT(readers[0].has_content());
  EXPECT(readers[1].has_content());

  expect_read(readers[1].read_unsigned(), 12, result);
  expect_read(readers[1].read_flag(), True, result);

  EXPECT_NOT(readers[0].has_content());
  EXPECT_NOT(readers[1].has_content());
}

static Harness CoreTextual = {
  .name = "Core::Writer::Textual",
};

VALIDATION_TEST(CoreTextual, simple_text) {
  Storage::Bytes<10> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << "Hello"_view << "World"_view;

  EXPECT(writer.is_valid());
  EXPECT_TEXT(buffer, "HelloWorld"_view);
}

VALIDATION_TEST(CoreTextual, prevent_overflow) {
  Storage::Bytes<10> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << "Hello"_view << "World!!!!"_view;

  EXPECT_NOT(writer.is_valid());
  EXPECT_TEXT(buffer.slice(0, 5), "Hello"_view);
}

VALIDATION_TEST(CoreTextual, integers) {
  Storage::Bytes<12> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << 120000 << -31 << 208;

  EXPECT(writer.is_valid());
  EXPECT_TEXT(buffer, "120000-31208"_view);
}

VALIDATION_TEST(CoreTextual, characters) {
  Storage::Bytes<8> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << S8(-128) << ':' << U8(255);

  EXPECT(writer.is_valid());
  EXPECT_TEXT(buffer, "-128:255"_view);
}

VALIDATION_TEST(CoreTextual, integer_limits) {
  Storage::Bytes<32> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << S32(-2147483647 - 1) << ':' << S64(-9223372036854775807LL - 1);

  EXPECT(writer.is_valid());
  EXPECT_TEXT(buffer, "-2147483648:-9223372036854775808"_view);
}

VALIDATION_TEST(CoreTextual, pointer_bounds) {
  Storage::Bytes<4> buffer;
  Writer::Textual writer(buffer.get_access());

  writer.set_pointer(Count::max);
  writer << 'x';

  EXPECT_EQ(writer.get_location(), writer.get_size());
  EXPECT_NOT(writer.is_valid());
}

VALIDATION_TEST(CoreTextual, invalid_writer_stops_writes) {
  Storage::Bytes<8> buffer;
  for (Count index = 0; index < buffer.get_size(); index++) {
    buffer[index] = '?';
  }

  Writer::Textual writer(buffer.get_access());

  writer << __builtin_inf();
  EXPECT_NOT(writer.is_valid());

  writer << U32(42) << "text"_view;
  EXPECT_EQ(writer.get_location(), Count(0));
  EXPECT_TEXT(buffer, "????????"_view);
}

VALIDATION_TEST(CoreTextual, integers_and_text) {
  Storage::Bytes<24> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << "Test Value: "_view << 412010 << " units"_view;

  EXPECT(writer.is_valid());
  EXPECT_TEXT(buffer, "Test Value: 412010 units"_view);
}

VALIDATION_TEST(CoreTextual, boolean) {
  Storage::Bytes<11> buffer;
  Writer::Textual writer(buffer.get_access());

  // C++ will narrow to int and should print 1 and 0
  writer << true << false;

  // Perimortem types print out the full value
  writer << True << False;

  EXPECT(writer.is_valid());
  EXPECT_TEXT(buffer, "10truefalse"_view);
}

VALIDATION_TEST(CoreTextual, floats) {
  Storage::Bytes<40> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << 12.08 << 0.0000812;

  // R32 and R64 expose their different decimal precision for the same source value.
  writer << R32(-2012.78102) << R64(-2012.78102);

  EXPECT(writer.is_valid());
  EXPECT_TEXT(buffer.get_view(), "12.080.0000812-2012.7810058-2012.78102\0\0"_view);
}

VALIDATION_TEST(CoreTextual, fractional_digits) {
  Storage::Bytes<32> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << R64(0.9999999999999999);
  EXPECT(writer.is_valid());
  for (Count index = 0; index < writer.get_location(); index++) {
    const U8 value = buffer[index];
    EXPECT(value == '.' || (value >= '0' && value <= '9'));
  }
}

VALIDATION_TEST(CoreTextual, negative_fraction) {
  Storage::Bytes<16> buffer;
  Writer::Textual writer(buffer.get_access());

  writer << R64(-0.5) << ':' << R32(-0.125);

  EXPECT(writer.is_valid());
  EXPECT_TEXT(View::Bytes(writer), "-0.5:-0.125"_view);
}

VALIDATION_TEST(CoreTextual, fraction_capacity) {
  Storage::Bytes<3> buffer("???"_view);
  Writer::Textual writer(buffer.get_access().slice(0, 2));

  writer << R64(1.5);

  EXPECT_NOT(writer.is_valid());
  EXPECT_EQ(writer.get_location(), Count(2));
  EXPECT_TEXT(buffer, "1.?"_view);

  Writer::Textual integral(buffer.get_access());
  integral << R64(1.0);

  EXPECT(integral.is_valid());
  EXPECT_TEXT(buffer, "1.0"_view);
}

VALIDATION_TEST(CoreTextual, multiple_writers) {
  Storage::Bytes<34> buffer;
  for (Count index = 0; index < buffer.get_size(); index++) {
    buffer[index] = '?';
  }

  Writer::Textual writers[] = {
    Writer::Textual(buffer.get_access()),
    Writer::Textual(buffer.get_access()),
  };

  writers[0] << "Sample text for testing!"_view;
  ASSERT_TEXT(buffer, "Sample text for testing!??????????"_view);

  writers[1] << "test: "_view << True;
  ASSERT_TEXT(buffer, "test: truet for testing!??????????"_view);

  writers[0] << " "_view << 13891;
  ASSERT_TEXT(buffer, "test: truet for testing! 13891????"_view);

  writers[1] << 79.8106;
  ASSERT_TEXT(buffer, "test: true79.8106esting! 13891????"_view);

  writers[0] << "Too much text!!"_view;
  ASSERT_TEXT(buffer, "test: true79.8106esting! 13891????"_view);

  EXPECT_NOT(writers[0].is_valid());
  EXPECT(writers[1].is_valid());
}

VALIDATION_TEST(CoreTextual, copy_state) {
  Storage::Bytes<8> buffer;
  for (Count index = 0; index < buffer.get_size(); index++) {
    buffer[index] = '?';
  }

  Writer::Textual original(buffer.get_access());
  original << "ab"_view;

  Writer::Textual copy(original);

  original << "cd"_view;
  copy << "XY"_view;
  EXPECT_EQ(original.get_location(), Count(4));
  EXPECT_EQ(copy.get_location(), Count(4));
  EXPECT_TEXT(buffer, "abXY????"_view);

  original << "12345"_view;

  Writer::Textual invalid_copy(original);
  EXPECT_NOT(original.is_valid());
  EXPECT_NOT(invalid_copy.is_valid());
  EXPECT_EQ(invalid_copy.get_location(), Count(4));

  invalid_copy << "z"_view;
  EXPECT_EQ(invalid_copy.get_location(), Count(4));
  EXPECT_TEXT(buffer, "abXY????"_view);
}
