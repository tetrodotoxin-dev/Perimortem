// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/reader/serial.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;

constexpr auto stream_endian = Data::ByteOrder::Little;

constexpr auto negate_flag = 0x10;
constexpr auto blob_flag = 0x20;

auto Reader::Serial::read() -> Value {
  if (!has_content()) {
    Diagnostics::Message<128> error_message(Diagnostics::Log::Level::Error);
    error_message << "Serial read overran data buffer while reading type at byte location "_view
                  << cursor << ". source_size="_view << source.get_size();

    cursor = Count(-1);
    return Value();
  }

  const Count field_start = cursor;
  auto data = source.get_data();
  auto byte_flag = data[cursor++];
  U8 encoded_size = byte_flag & 0xF;
  if (cursor + encoded_size > source.get_size()) {
    Diagnostics::Message<128> error_message(Diagnostics::Log::Level::Error);
    error_message << "Serial read overran data buffer while reading value at byte location "_view
                  << cursor << ". source_size="_view << source.get_size() << " encoded_size="_view
                  << encoded_size;

    cursor = Count(-1);
    return Value();
  }

  U64 magnitude;
  switch (encoded_size) {
  case 1:
    magnitude = source[cursor];
    break;
  case 2: {
    magnitude = Data::read<stream_endian, U16>(data + cursor);
    break;
  }

  case 4: {
    magnitude = Data::read<stream_endian, U32>(data + cursor);
    break;
  }

  case 8:
    magnitude = Data::read<stream_endian, U64>(data + cursor);
    break;
  default: {
    Diagnostics::Message<128> error_message(Diagnostics::Log::Level::Error);
    error_message << "Serial read found invalid encoding size "_view << (encoded_size)
                  << " at byte location "_view << cursor << "."_view;

    cursor = Count(-1);
    return Value();
  }
  }

  cursor += encoded_size;

  const Bool negative = (byte_flag & negate_flag) != 0;
  constexpr U64 signed_maximum = U64(-1) >> 1;
  const U64 limit = negative ? signed_maximum + 1 : signed_maximum;
  if (magnitude > limit) [[unlikely]] {
    Diagnostics::Message<128> error_message(Diagnostics::Log::Level::Error);
    error_message << "Serial magnitude exceeds the signed range at byte location "_view
                  << field_start << '.';

    cursor = Count(-1);
    return Value();
  }

  // Reconstruct the original two's complement bits with unsigned subtraction.
  // This restores the minimum S64 without signed overflow.
  U64 signed_bits = magnitude;
  if (negative) {
    signed_bits = U64(0) - magnitude;
  }

  S64 value;
  Data::copy(Data::cast<U8>(&value), signed_bits);

  if (!(byte_flag & blob_flag)) {
    return Value(value);
  }

  if (value < 0) {
    Diagnostics::Message<128> error_message(Diagnostics::Log::Level::Error);
    error_message << "Serial read found a negative blob size at byte location "_view << field_start
                  << "."_view;

    cursor = Count(-1);
    return Value();
  }

  const Count blob_size = Count(value);
  const Count source_size = source.get_size();
  if (cursor > source_size || blob_size > source_size - cursor) [[unlikely]] {
    Diagnostics::Message<128> error_message(Diagnostics::Log::Level::Error);
    error_message << "Serial read of blob sized "_view << value
                  << " bytes overran source buffer at location "_view << cursor
                  << ". source_size="_view << source.get_size() << " blob_size="_view << value;

    cursor = Count(-1);
    return Value();
  }

  // The returned View references bytes in the Serial source. Advance past that
  // range so the next read begins at the following field.
  auto blob_start = data + cursor;
  cursor += blob_size;
  if (blob_size == 0) {
    return View::Bytes();
  }

  return View::Bytes(blob_start[0], blob_size);
}

auto Reader::Serial::read_value() -> S64 {
  return read().get_value();
}

auto Reader::Serial::read_blob() -> View::Bytes {
  return read().get_view();
}
