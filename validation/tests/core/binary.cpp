// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/reader/binary.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/binary.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;

static Harness CoreBinaryReader = {
  .name = "Core::Reader::Binary",
};

template <typename T>
static auto expect_read(Storage::Option<T> actual, T expected, Test::TestResult& result) -> void {
  auto value_visitor = [&](T value) { EXPECT_EQ(value, expected); };

  auto missing_value_visitor = [&] { EXPECT(false); };

  actual.visit(value_visitor, missing_value_visitor);
}

VALIDATION_TEST(CoreBinaryReader, little_unsigned) {

  Storage::Bytes<15> source(
      "\xAB"                                   // Read 1 byte.
      "IREP"                                   // Read 4 bytes.
      "\x34\x12"                               // Read 2 bytes.
      "\xEF\xCD\xAB\x89\x67\x45\x23\x01"_view  // Read 8 bytes.
  );
  Reader::Binary<Data::ByteOrder::Little> reader(source);

  expect_read(reader.read_u8(), U8(0xAB), result);
  expect_read(reader.read_u32(), U32('PERI'), result);
  expect_read(reader.read_u16(), U16(0x1234), result);
  expect_read(reader.read_u64(), U64(0x0123456789ABCDEF), result);
  EXPECT_EQ(reader.get_location(), reader.get_size());
}

VALIDATION_TEST(CoreBinaryReader, little_endian_signed) {

  Storage::Bytes<15> source(
      "\xD6"
      "\x18\xFC"
      "\x60\x79\xFE\xFF"
      "\x00\x36\x65\xC4\xFF\xFF\xFF\xFF"_view);
  Reader::Binary<Data::ByteOrder::Little> reader(source);

  expect_read(reader.read_s8(), S8(-42), result);
  expect_read(reader.read_s16(), S16(-1000), result);
  expect_read(reader.read_s32(), S32(-100000), result);
  expect_read(reader.read_s64(), S64(-1000000000LL), result);
  EXPECT_EQ(reader.get_location(), reader.get_size());
}

VALIDATION_TEST(CoreBinaryReader, little_endian_reals) {

  Storage::Bytes<12> source(
      "\x00\x00\x40\x40"                       // R32.
      "\x00\x00\x00\x00\x00\x00\xF8\x3F"_view  // R64
  );
  Reader::Binary<Data::ByteOrder::Little> reader(source);

  expect_read(reader.read_r32(), R32(3.0f), result);
  expect_read(reader.read_r64(), R64(1.5), result);
  EXPECT_EQ(reader.get_location(), reader.get_size());
}

VALIDATION_TEST(CoreBinaryReader, big_endian_unsigned) {

  Storage::Bytes<15> source(
      "\xAB"                                   // Read 1 byte.
      "PERI"                                   // Read 4 bytes.
      "\x12\x34"                               // Read 2 bytes.
      "\x01\x23\x45\x67\x89\xAB\xCD\xEF"_view  // Read 8 bytes.
  );
  Reader::Binary<Data::ByteOrder::Big> reader(source);

  expect_read(reader.read_u8(), U8(0xAB), result);
  expect_read(reader.read_u32(), U32('PERI'), result);
  expect_read(reader.read_u16(), U16(0x1234), result);
  expect_read(reader.read_u64(), U64(0x0123456789ABCDEF), result);
  EXPECT_EQ(reader.get_location(), reader.get_size());
}

VALIDATION_TEST(CoreBinaryReader, big_endian_signed) {

  Storage::Bytes<15> source(
      "\xD6"
      "\xFC\x18"
      "\xFF\xFE\x79\x60"
      "\xFF\xFF\xFF\xFF\xC4\x65\x36\x00"_view);
  Reader::Binary<Data::ByteOrder::Big> reader(source);

  expect_read(reader.read_s8(), S8(-42), result);
  expect_read(reader.read_s16(), S16(-1000), result);
  expect_read(reader.read_s32(), S32(-100000), result);
  expect_read(reader.read_s64(), S64(-1000000000LL), result);
  EXPECT_EQ(reader.get_location(), reader.get_size());
}

VALIDATION_TEST(CoreBinaryReader, big_endian_reals) {

  Storage::Bytes<12> source(
      "\x40\x40\x00\x00"                       // R32.
      "\x3F\xF8\x00\x00\x00\x00\x00\x00"_view  // R64
  );
  Reader::Binary<Data::ByteOrder::Big> reader(source);

  expect_read(reader.read_r32(), R32(3.0f), result);
  expect_read(reader.read_r64(), R64(1.5), result);
  EXPECT_EQ(reader.get_location(), reader.get_size());
}

VALIDATION_TEST(CoreBinaryReader, raw_bytes) {

  Reader::Binary<Data::ByteOrder::Big> reader("Hello, World!"_view);

  expect_read(reader.read_bytes(5), "Hello"_view, result);
  EXPECT_EQ(reader.get_location(), Count(5));
  reader.read_bytes(2);
  expect_read(reader.read_bytes(5), "World"_view, result);
  EXPECT_NOT(reader.read_bytes(12));
  EXPECT_EQ(reader.get_location(), Count(12));
  expect_read(reader.read_bytes(1), "!"_view, result);
}

VALIDATION_TEST(CoreBinaryReader, overflow_read) {

  Reader::Binary<Data::ByteOrder::Little> reader("\xAB\xCD"_view);

  // A wider read cannot consume part of its scalar. The caller can retry at
  // the same position with a type that fits the remaining bytes.
  EXPECT_NOT(reader.read_u32());
  EXPECT_EQ(reader.get_location(), Count(0));
  expect_read(reader.read_u8(), U8(0xAB), result);

  EXPECT_NOT(reader.read_u16());
  EXPECT_EQ(reader.get_location(), Count(1));
  expect_read(reader.read_u8(), U8(0xCD), result);
}

VALIDATION_TEST(CoreBinaryReader, set_location) {

  Storage::Bytes<6> source("\x0A\x00\x14\x00\x1E\x00"_view);
  Reader::Binary<Data::ByteOrder::Little> reader(source);

  expect_read(reader.read_u16(), U16(0x0A), result);

  // Read from an arbitrary byte offset. Binary readers do not realign.
  reader.set_location(1);
  expect_read(reader.read_u16(), U16(0x1400), result);
}

VALIDATION_TEST(CoreBinaryReader, invalid_pointer) {

  Reader::Binary<Data::ByteOrder::Little> reader("\x0A\x00"_view);

  reader.set_location(Count(-1));
  EXPECT_EQ(reader.get_location(), Count(-1));
  EXPECT_NOT(reader.read_u16());
  EXPECT_EQ(reader.get_location(), Count(-1));
}

VALIDATION_TEST(CoreBinaryReader, multiple_readers) {

  Storage::Bytes<6> source("\x01\x00\x02\x00\x03\x00"_view);
  Reader::Binary<Data::ByteOrder::Little> readers[] = {
    Reader::Binary<Data::ByteOrder::Little>(source),
    Reader::Binary<Data::ByteOrder::Little>(source)};

  expect_read(readers[0].read_u16(), U16(1), result);
  expect_read(readers[1].read_u16(), U16(1), result);
  EXPECT_EQ(readers[0].get_location(), Count(2));
  EXPECT_EQ(readers[1].get_location(), Count(2));

  expect_read(readers[0].read_u16(), U16(0x02), result);
  EXPECT_EQ(readers[0].get_location(), Count(4));
  EXPECT_EQ(readers[1].get_location(), Count(2));
}

// Zero and an empty view are valid read results, including an empty view at the
// end of input. Option is empty only when the requested bytes are unavailable.
// Exercise this distinction during constant evaluation and through the runtime
// API.
static constexpr auto optional_reads() -> Bool {
  const U8 bytes[] = {0, 0, 0, 0};

  auto reader = Reader::Binary<Data::ByteOrder::Little>(View::Bytes{bytes});
  const auto zero = reader.read_u32();
  const auto empty = reader.read_bytes(0);
  auto is_zero = [](U32 value) { return value == 0 ? True : False; };

  auto missing_is_zero = []() { return False; };

  const Bool zero_is_valid = zero.visit(is_zero, missing_is_zero);
  auto is_empty = [](View::Bytes value) { return value.is_empty() ? True : False; };

  auto missing_is_empty = []() { return False; };

  const Bool empty_is_valid = empty.visit(is_empty, missing_is_empty);
  if (!zero_is_valid || !empty_is_valid) {
    return False;
  }

  const auto past_end = reader.read_u8();
  const Count location = reader.get_location();
  if (past_end || location != sizeof(bytes)) {
    return False;
  }

  const auto retry = reader.read_bytes(0);
  auto retry_empty = [](View::Bytes value) { return value.is_empty() ? True : False; };

  auto missing_retry_empty = []() { return False; };

  const Bool retry_is_valid = retry.visit(retry_empty, missing_retry_empty);
  if (!retry_is_valid) {
    return False;
  }

  reader.reset();

  const auto restored = reader.read_u32();
  auto restored_zero = [](U32 value) { return value == 0 ? True : False; };

  auto missing_restored_zero = []() { return False; };

  return restored.visit(restored_zero, missing_restored_zero);
}

static_assert(optional_reads());

VALIDATION_TEST(CoreBinaryReader, optional_values) {
  EXPECT(optional_reads());

  auto reader = Reader::Binary<Data::ByteOrder::Little>(View::Bytes());
  EXPECT_NOT(reader.read_u8());
  EXPECT_NOT(reader.read_u16());
  EXPECT_NOT(reader.read_u32());
  EXPECT_NOT(reader.read_u64());
  EXPECT_NOT(reader.read_s8());
  EXPECT_NOT(reader.read_s16());
  EXPECT_NOT(reader.read_s32());
  EXPECT_NOT(reader.read_s64());
  EXPECT_NOT(reader.read_r32());
  EXPECT_NOT(reader.read_r64());
  EXPECT_EQ(reader.get_location(), Count(0));
}

static Harness CoreBinaryWriter = {
  .name = "Core::Writer::Binary",
};

VALIDATION_TEST(CoreBinaryWriter, little_unsigned) {

  Storage::Bytes<15> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> writer(buffer);

  writer << U8(0xAB) << U16(0x1234) << U32('PERI') << U64(0x0123456789ABCDEF);

  EXPECT(writer.is_valid());
  EXPECT_EQ(writer.get_location(), Count(15));
  EXPECT_HEX(
      buffer,
      "\xAB"
      "\x34\x12"
      "IREP"
      "\xEF\xCD\xAB\x89\x67\x45\x23\x01"_view);
}

VALIDATION_TEST(CoreBinaryWriter, little_endian_signed) {

  Storage::Bytes<15> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> writer(buffer);

  writer << S8(-42) << S16(-1000) << S32(-100000) << S64(-1000000000LL);

  EXPECT(writer.is_valid());
  EXPECT_HEX(
      buffer,
      "\xD6"
      "\x18\xFC"
      "\x60\x79\xFE\xFF"
      "\x00\x36\x65\xC4\xFF\xFF\xFF\xFF"_view);
}

VALIDATION_TEST(CoreBinaryWriter, little_endian_reals) {

  // R32 value 3 uses bits 0x40400000 and R64 value 1.5 uses bits
  // 0x3FF8000000000000.

  Storage::Bytes<12> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> writer(buffer);

  writer << R32(3.0f) << R64(1.5);

  EXPECT(writer.is_valid());
  EXPECT_HEX(
      buffer,
      "\x00\x00\x40\x40"
      "\x00\x00\x00\x00\x00\x00\xF8\x3F"_view);
}

VALIDATION_TEST(CoreBinaryWriter, big_endian_unsigned) {

  Storage::Bytes<15> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Big> writer(buffer);

  writer << U8(0xAB) << U16(0x1234) << U32('PERI') << U64(0x0123456789ABCDEF);

  EXPECT(writer.is_valid());
  EXPECT_EQ(writer.get_location(), Count(15));
  EXPECT_HEX(
      buffer,
      "\xAB"
      "\x12\x34"
      "PERI"
      "\x01\x23\x45\x67\x89\xAB\xCD\xEF"_view);
}

VALIDATION_TEST(CoreBinaryWriter, big_endian_signed) {

  Storage::Bytes<15> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Big> writer(buffer);

  writer << S8(-42) << S16(-1000) << S32(-100000) << S64(-1000000000LL);

  EXPECT(writer.is_valid());
  EXPECT_HEX(
      buffer,
      "\xD6"
      "\xFC\x18"
      "\xFF\xFE\x79\x60"
      "\xFF\xFF\xFF\xFF\xC4\x65\x36\x00"_view);
}

VALIDATION_TEST(CoreBinaryWriter, big_endian_reals) {

  // R32 value 3 uses bits 0x40400000 and R64 value 1.5 uses bits
  // 0x3FF8000000000000.

  Storage::Bytes<12> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Big> writer(buffer);

  writer << R32(3.0f) << R64(1.5);

  EXPECT(writer.is_valid());
  EXPECT_HEX(
      buffer,
      "\x40\x40\x00\x00"
      "\x3F\xF8\x00\x00\x00\x00\x00\x00"_view);
}

VALIDATION_TEST(CoreBinaryWriter, big_endian_vector) {

  Storage::Vector<U16, 3> values = {{
    U16(0x0102),
    U16(0x0304),
    U16(0x0506),
  }};

  Storage::Bytes<6> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Big> writer(buffer);

  writer << values.get_view();

  EXPECT(writer.is_valid());
  EXPECT_HEX(buffer, "\x01\x02\x03\x04\x05\x06"_view);
}

VALIDATION_TEST(CoreBinaryWriter, native_vector) {

  Storage::Vector<U32, 2> values = {{
    U32(0x01020304),
    U32(0x05060708),
  }};

  constexpr Count value_bytes = sizeof(U32) * 2;
  Storage::Bytes<value_bytes> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> writer(buffer);
  writer << values.get_view();

  EXPECT(writer.is_valid());
  EXPECT_EQ(writer.get_location(), value_bytes);
  EXPECT(
      Data::compare(
          buffer.get_view().get_data(), Data::cast<const U8>(values.get_view().get_data()),
          value_bytes));
}

VALIDATION_TEST(CoreBinaryWriter, raw_bytes) {

  Storage::Bytes<9> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> writer(buffer);

  writer << "blob data"_view;

  EXPECT(writer.is_valid());
  EXPECT_TEXT(buffer, "blob data"_view);
}

VALIDATION_TEST(CoreBinaryWriter, overflow) {

  Storage::Bytes<3> buffer;
  for (Count index = 0; index < buffer.get_size(); index++) {
    buffer[index] = '?';
  }

  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> writer(buffer);

  writer << U32('PERI');

  EXPECT_NOT(writer.is_valid());
  EXPECT_EQ(writer.get_location(), Count(0));
  EXPECT_TEXT(buffer, "???"_view);

  writer << U8(1);
  EXPECT_EQ(writer.get_location(), Count(0));
  EXPECT_TEXT(buffer, "???"_view);
}

VALIDATION_TEST(CoreBinaryWriter, set_pointer) {

  Storage::Bytes<6> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> writer(buffer);

  writer << U16(0x0A0B) << U16(0x0C0D);
  EXPECT_EQ(writer.get_location(), Count(4));

  writer.set_pointer(0);
  writer << U16(0x1234);

  EXPECT(writer.is_valid());
  EXPECT_HEX(
      buffer,
      "\x34\x12"
      "\x0D\x0C\0\0"_view);
}

VALIDATION_TEST(CoreBinaryWriter, multiple_writers) {

  Storage::Bytes<4> buffer;
  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> writers[] = {
    ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little>(buffer),
    ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little>(buffer),
  };

  writers[0] << U16(0xAAAA);

  // Both writers begin at zero, so the second writer replaces the first value.
  writers[1] << U16(0xBBBB);

  // The first writer retains its separate cursor and continues at position two.
  writers[0] << U16(0xCCCC);

  EXPECT(writers[0].is_valid());
  EXPECT(writers[1].is_valid());
  EXPECT_HEX(buffer, "\xBB\xBB\xCC\xCC"_view);
}

VALIDATION_TEST(CoreBinaryWriter, copy_state) {

  Storage::Bytes<8> buffer;
  for (Count index = 0; index < buffer.get_size(); index++) {
    buffer[index] = '?';
  }

  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> original(buffer);
  original << U16(0x1122);

  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> copy(original);

  original << U16(0x3344);
  copy << U16(0x5566);
  EXPECT_EQ(original.get_location(), Count(4));
  EXPECT_EQ(copy.get_location(), Count(4));
  EXPECT_HEX(buffer, "\x22\x11\x66\x55????"_view);

  original << U64(0);

  ::Perimortem::Core::Writer::Binary<Perimortem::Core::Data::ByteOrder::Little> invalid_copy(
      original);
  EXPECT_NOT(original.is_valid());
  EXPECT_NOT(invalid_copy.is_valid());
  EXPECT_EQ(invalid_copy.get_location(), Count(4));

  invalid_copy << U8(0xAA);
  EXPECT_EQ(invalid_copy.get_location(), Count(4));
  EXPECT_HEX(buffer, "\x22\x11\x66\x55????"_view);
}

template <Data::ByteOrder order>
static constexpr auto word_bytes() -> Storage::Bytes<12> {
  Storage::Bytes<12> bytes;
  Writer::Binary<order> writer(bytes.get_access());
  writer << U64(0x0102030405060708ULL);
  writer << U32(0x090a0b0c);
  return bytes;
}

constexpr auto callback = [] {
  const auto bytes = word_bytes<Data::ByteOrder::Big>();
  Reader::Binary<Data::ByteOrder::Big> reader(View::Bytes(bytes.get_view().get_data()[0], 12));
  const auto first = reader.read_u64();
  const auto second = reader.read_u32();
  const auto past_end = reader.read_u32();
  auto value_visitor = [&](U64 first_value) {
    auto value_visitor = [&](U32 second_value) {
      return first_value == 0x0102030405060708ULL && second_value == 0x090a0b0c && !past_end &&
                     !reader.has_content()
                 ? True
                 : False;
    };

    auto missing_value_visitor = []() { return False; };

    return second.visit(value_visitor, missing_value_visitor);
  };

  auto missing_value_visitor = []() { return False; };

  return first.visit(value_visitor, missing_value_visitor);
};

static_assert(callback());

// Literal bytes pin both byte orders independently of the writer and reader.
// Runtime and constant evaluation must produce the same stream, including
// the transition from a U64 to a U32 without padding.
VALIDATION_TEST(CoreBinaryReader, constant_word_io) {
  static constexpr auto little = word_bytes<Data::ByteOrder::Little>();
  static constexpr auto big = word_bytes<Data::ByteOrder::Big>();
  const U8 expected_little[] = {8, 7, 6, 5, 4, 3, 2, 1, 12, 11, 10, 9};

  const U8 expected_big[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};

  EXPECT(Data::compare(little.get_view().get_data(), expected_little, 12));
  EXPECT(Data::compare(big.get_view().get_data(), expected_big, 12));
  EXPECT(
      Data::compare(
          word_bytes<Data::ByteOrder::Little>().get_view().get_data(), little.get_view().get_data(),
          12));
  EXPECT(
      Data::compare(
          word_bytes<Data::ByteOrder::Big>().get_view().get_data(), big.get_view().get_data(), 12));

  Reader::Binary<Data::ByteOrder::Little> le(View::Bytes(little.get_view().get_data()[0], 12));
  Reader::Binary<Data::ByteOrder::Big> be(View::Bytes(big.get_view().get_data()[0], 12));
  auto check_little_word = [&](U64 value) { EXPECT_EQ(value, U64(0x0102030405060708ULL)); };

  auto missing_little_word = [&] { EXPECT(false); };

  le.read_u64().visit(check_little_word, missing_little_word);

  auto check_big_word = [&](U64 value) { EXPECT_EQ(value, U64(0x0102030405060708ULL)); };

  auto missing_big_word = [&] { EXPECT(false); };

  be.read_u64().visit(check_big_word, missing_big_word);

  auto check_little_tail = [&](U32 value) { EXPECT_EQ(value, U32(0x090a0b0c)); };

  auto missing_little_tail = [&] { EXPECT(false); };

  le.read_u32().visit(check_little_tail, missing_little_tail);

  auto check_big_tail = [&](U32 value) { EXPECT_EQ(value, U32(0x090a0b0c)); };

  auto missing_big_tail = [&] { EXPECT(false); };

  be.read_u32().visit(check_big_tail, missing_big_tail);
}
