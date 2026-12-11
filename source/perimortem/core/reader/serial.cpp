// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/reader/serial.hpp"

#include "toolchain/compile/source_location.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/diagnostics/source.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;

constexpr auto stream_endian = Data::ByteOrder::Little;

constexpr auto negate_flag = 0x10;
constexpr auto blob_flag = 0x20;

enum class ReadFailure : U8 {
  MissingType,
  TruncatedValue,
  InvalidEncodingSize,
  MagnitudeOverflow,
  NegativeBlobSize,
  TruncatedBlob,
};

// Invalidate the cursor before a log sink can observe the failed read. The
// decoder's normal stack frame does not reserve the diagnostic buffer.
[[gnu::cold, clang::noinline]] static auto fail_read(
    Reader::Serial& reader,
    ReadFailure failure,
    Count position,
    U64 size = 0,
    Toolchain::Compile::SourceLocation location = Toolchain::Compile::SourceLocation::current())
    -> Reader::Serial::Value {
  reader.set_location(Count(-1));

  const auto describe = [&](Diagnostics::Message& message) {
    switch (failure) {
    case ReadFailure::MissingType:
      message << "Serial read overran data buffer while reading type at byte location "_view
              << position << ". source_size="_view << reader.get_size();
      break;
    case ReadFailure::TruncatedValue:
      message << "Serial read overran data buffer while reading value at byte location "_view
              << position << ". source_size="_view << reader.get_size() << " encoded_size="_view
              << size;
      break;
    case ReadFailure::InvalidEncodingSize:
      message << "Serial read found invalid encoding size "_view << size
              << " at byte location "_view << position << '.';
      break;
    case ReadFailure::MagnitudeOverflow:
      message << "Serial magnitude exceeds the signed range at byte location "_view << position
              << '.';
      break;
    case ReadFailure::NegativeBlobSize:
      message << "Serial read found a negative blob size at byte location "_view << position << '.';
      break;
    case ReadFailure::TruncatedBlob:
      message << "Serial read of blob sized "_view << size
              << " bytes overran source buffer at location "_view << position
              << ". source_size="_view << reader.get_size() << " blob_size="_view << size;
      break;
    }
  };

  Diagnostics::Message::write<128>(
      Diagnostics::Log::Level::Error, describe, Diagnostics::Source(location));
  return Reader::Serial::Value();
}

auto Reader::Serial::read() -> Value {
  if (!has_content()) [[unlikely]] {
    return fail_read(*this, ReadFailure::MissingType, cursor);
  }

  const Count field_start = cursor;
  auto data = source.get_data();
  auto byte_flag = data[cursor++];
  U8 encoded_size = byte_flag & 0xF;
  if (cursor + encoded_size > source.get_size()) [[unlikely]] {
    return fail_read(*this, ReadFailure::TruncatedValue, cursor, encoded_size);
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
  default:
    return fail_read(*this, ReadFailure::InvalidEncodingSize, cursor, encoded_size);
  }

  cursor += encoded_size;

  const Bool negative = (byte_flag & negate_flag) != 0;
  constexpr U64 signed_maximum = U64(-1) >> 1;
  const U64 limit = negative ? signed_maximum + 1 : signed_maximum;
  if (magnitude > limit) [[unlikely]] {
    return fail_read(*this, ReadFailure::MagnitudeOverflow, field_start);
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

  if (value < 0) [[unlikely]] {
    return fail_read(*this, ReadFailure::NegativeBlobSize, field_start);
  }

  const Count blob_size = Count(value);
  const Count source_size = source.get_size();
  if (cursor > source_size || blob_size > source_size - cursor) [[unlikely]] {
    return fail_read(*this, ReadFailure::TruncatedBlob, cursor, U64(value));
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
