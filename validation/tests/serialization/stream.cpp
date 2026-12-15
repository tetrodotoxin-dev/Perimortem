// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "toolchain/validation/test.hpp"

#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/binary.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/serialization/stream/binary.hpp"
#include "perimortem/serialization/stream/textual.hpp"
#include "validation/tests/serialization/codecs_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;
using namespace Toolchain::Validation;

static Harness SerializationStream = {
  .name = "Serialization::Stream",
};

VALIDATION_TEST(SerializationStream, c_abi) {
  EXPECT_EQ(perimortem_validation_streams(), U32(0));
}

VALIDATION_TEST(SerializationStream, binary_endian) {
  Thread::Bytes output = Thread::Bytes();

  Stream::Binary writer(output, Data::ByteOrder::Little);

  writer << U16(0x1234) << U32(0xAABBCCDD) << "OK"_view;

  ASSERT_EQ(output.get_size(), Count(8));
  EXPECT_EQ(output.get_view().get_data()[0], U8(0x34));
  EXPECT_EQ(output.get_view().get_data()[1], U8(0x12));
  EXPECT_EQ(output.get_view().get_data()[2], U8(0xDD));
  EXPECT_EQ(output.get_view().get_data()[3], U8(0xCC));
  EXPECT_EQ(output.get_view().get_data()[4], U8(0xBB));
  EXPECT_EQ(output.get_view().get_data()[5], U8(0xAA));
  EXPECT_EQ(output.get_view().get_data()[6], U8('O'));
  EXPECT_EQ(output.get_view().get_data()[7], U8('K'));
}

VALIDATION_TEST(SerializationStream, big_endian) {
  Thread::Bytes output = Thread::Bytes();

  Stream::Binary writer(output, Data::ByteOrder::Big);

  writer << U16(0x1234) << U32(0xAABBCCDD);

  ASSERT_EQ(output.get_size(), Count(6));
  EXPECT_EQ(output.get_view().get_data()[0], U8(0x12));
  EXPECT_EQ(output.get_view().get_data()[1], U8(0x34));
  EXPECT_EQ(output.get_view().get_data()[2], U8(0xAA));
  EXPECT_EQ(output.get_view().get_data()[3], U8(0xBB));
  EXPECT_EQ(output.get_view().get_data()[4], U8(0xCC));
  EXPECT_EQ(output.get_view().get_data()[5], U8(0xDD));
}

VALIDATION_TEST(SerializationStream, binary_reals) {
  Storage::Bytes<12> expected;
  Writer::Binary<Data::ByteOrder::Little> expected_writer(expected.get_access());
  expected_writer << R32(12.5) << R64(-0.125);

  Thread::Bytes output = Thread::Bytes();

  Stream::Binary writer(output, Data::ByteOrder::Little);
  writer << R32(12.5) << R64(-0.125);

  EXPECT(output.get_view() == expected.get_view());
}

VALIDATION_TEST(SerializationStream, binary_appends) {
  Thread::Bytes output("prefix"_view);
  Stream::Binary writer(output, Data::ByteOrder::Little);

  writer << View::Bytes() << U16(0x1234);

  ASSERT_EQ(output.get_size(), Count(8));
  EXPECT_TEXT(output.slice(0, 6), "prefix"_view);
  EXPECT_EQ(output.get_view().get_data()[6], U8(0x34));
  EXPECT_EQ(output.get_view().get_data()[7], U8(0x12));

  output.resize(3);
  writer << U8('!');

  EXPECT_TEXT(output.get_view(), "pre!"_view);
}

VALIDATION_TEST(SerializationStream, managed_write) {
  Allocator::Arena arena;
  Managed::Bytes output(arena);

  Stream::Binary writer(output, Data::ByteOrder::Little);

  writer << U8(0x7F) << U16(0x1234);

  ASSERT_EQ(output.get_size(), Count(3));
  EXPECT_EQ(output.get_view().get_data()[0], U8(0x7F));
  EXPECT_EQ(output.get_view().get_data()[1], U8(0x34));
  EXPECT_EQ(output.get_view().get_data()[2], U8(0x12));
}

VALIDATION_TEST(SerializationStream, vector_write) {
  Storage::Vector<U16, 3> values = {{
    U16(0x0102),
    U16(0x0304),
    U16(0x0506),
  }};

  Thread::Bytes output = Thread::Bytes();

  Stream::Binary writer(output, Data::ByteOrder::Big);

  writer << values.get_view();

  ASSERT_EQ(output.get_size(), Count(6));
  EXPECT_EQ(output.get_view().get_data()[0], U8(0x01));
  EXPECT_EQ(output.get_view().get_data()[1], U8(0x02));
  EXPECT_EQ(output.get_view().get_data()[2], U8(0x03));
  EXPECT_EQ(output.get_view().get_data()[3], U8(0x04));
  EXPECT_EQ(output.get_view().get_data()[4], U8(0x05));
  EXPECT_EQ(output.get_view().get_data()[5], U8(0x06));
}

VALIDATION_TEST(SerializationStream, native_vector) {
  Storage::Vector<U32, 3> values = {{
    U32(0x01020304),
    U32(0x11223344),
    U32(0xAABBCCDD),
  }};

  Thread::Bytes output = Thread::Bytes();

  Stream::Binary writer(output, Data::ByteOrder::Native);

  writer << values.get_view();

  const auto native_data = Data::cast<const U8>(values.get_view().get_data());
  const View::Bytes native_bytes(native_data[0], values.get_size() * sizeof(U32));
  EXPECT_EQ(output.get_size(), native_bytes.get_size());
  EXPECT(output.get_view() == native_bytes);
}

VALIDATION_TEST(SerializationStream, textual_api) {
  Thread::Bytes output = Thread::Bytes();

  Stream::Textual writer(output);

  writer << "value="_view << U32(120000) << ","_view << S32(-31) << " "_view << True;

  EXPECT_TEXT(output, "value=120000,-31 true"_view);
}

VALIDATION_TEST(SerializationStream, textual_appends) {
  Thread::Bytes output("prefix="_view);
  Stream::Textual writer(output);

  writer << U8(42) << ";payload"_view;

  EXPECT_TEXT(output, "prefix=42;payload"_view);

  output.resize(7);
  writer << U8(9);

  EXPECT_TEXT(output, "prefix=9"_view);
}

VALIDATION_TEST(SerializationStream, interleaved) {
  Thread::Bytes output(128);
  Stream::Binary binary(output, Data::ByteOrder::Little);
  Stream::Textual textual(output);

  textual << "a"_view;
  binary << U16(0x6362);
  textual << U8(4);
  binary << U8('d');

  EXPECT_TEXT(output, "abc4d"_view);
}

VALIDATION_TEST(SerializationStream, managed_textual) {
  Allocator::Arena arena;
  Managed::Bytes output(arena);

  Stream::Textual writer(output);

  writer << R32(12.5) << " "_view << False;

  EXPECT_TEXT(output.get_view(), "12.5 false"_view);
}

VALIDATION_TEST(SerializationStream, invalid_textual_value) {
  Thread::Bytes output("prefix"_view);
  Stream::Textual writer(output);
  const Count capacity = output.get_capacity();

  writer << R64(__builtin_inf()) << "discarded"_view;

  EXPECT_NOT(writer.is_valid());
  EXPECT_TEXT(output, "prefix"_view);
  EXPECT_EQ(output.get_capacity(), capacity);
}
