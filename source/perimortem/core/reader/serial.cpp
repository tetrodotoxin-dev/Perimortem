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

// Serial formats rejected fields in a separate stack frame. Successful reads reserve no space for
// the 128 byte diagnostic buffer.
[[gnu::cold, clang::noinline]] static auto fail_read(
    ReadFailure failure,
    Count position,
    Count source_size,
    U64 size = 0,
    Toolchain::Compile::SourceLocation location = Toolchain::Compile::SourceLocation::current())
    -> Storage::Option<Reader::Serial::Value> {
  const auto describe = [&](Diagnostics::Message& message) {
    switch (failure) {
    case ReadFailure::MissingType:
      message << "Serial read overran data buffer while reading type at byte location "_view
              << position << ". source_size="_view << source_size;
      break;
    case ReadFailure::TruncatedValue:
      message << "Serial read overran data buffer while reading value at byte location "_view
              << position << ". source_size="_view << source_size << " encoded_size="_view << size;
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
              << ". source_size="_view << source_size << " blob_size="_view << size;
      break;
    }
  };

  Diagnostics::Message::write<128>(
      Diagnostics::Log::Level::Error, describe, Diagnostics::Source(location));
  return {};
}

auto Reader::Serial::read() -> Storage::Option<Value> {
  const Count source_size = source.get_size();
  Count index = cursor;
  const Count field_start = index;
  if (index >= source_size) [[unlikely]] {
    return fail_read(ReadFailure::MissingType, field_start, source_size);
  }

  const auto* data = source.get_data();
  const U8 byte_flag = data[index++];
  const U8 encoded_size = byte_flag & 0xF;
  if (encoded_size > source_size - index) [[unlikely]] {
    return fail_read(ReadFailure::TruncatedValue, index, source_size, encoded_size);
  }

  U64 magnitude;
  switch (encoded_size) {
  case 1:
    magnitude = data[index];
    break;
  case 2:
    magnitude = Data::read<stream_endian, U16>(data + index);
    break;
  case 4:
    magnitude = Data::read<stream_endian, U32>(data + index);
    break;
  case 8:
    magnitude = Data::read<stream_endian, U64>(data + index);
    break;
  default:
    return fail_read(ReadFailure::InvalidEncodingSize, index, source_size, encoded_size);
  }

  index += encoded_size;

  const Bool negative = (byte_flag & negate_flag) != 0;
  constexpr U64 signed_maximum = U64(-1) >> 1;
  const U64 limit = negative ? signed_maximum + 1 : signed_maximum;
  if (magnitude > limit) [[unlikely]] {
    return fail_read(ReadFailure::MagnitudeOverflow, field_start, source_size);
  }

  // Reconstruct the original two's complement bits with unsigned subtraction. This restores the
  // minimum S64 without signed overflow.
  U64 signed_bits = magnitude;
  if (negative) {
    signed_bits = U64(0) - magnitude;
  }

  const S64 value = Data::bit_cast<S64>(signed_bits);
  if (!(byte_flag & blob_flag)) {
    cursor = index;
    return Value(value);
  }

  if (value < 0) [[unlikely]] {
    return fail_read(ReadFailure::NegativeBlobSize, field_start, source_size);
  }

  if (U64(value) > source_size - index) [[unlikely]] {
    return fail_read(ReadFailure::TruncatedBlob, index, source_size, U64(value));
  }

  // The returned View references bytes in the Serial source. Advance past that range so the next
  // read begins at the following field.
  const Count blob_size(value);
  cursor = index + blob_size;
  if (blob_size == 0) {
    return Value(View::Bytes());
  }

  return Value(View::Bytes(data[index], blob_size));
}

auto Reader::Serial::read_value() -> Storage::Option<S64> {
  const Count start = cursor;
  const auto field = read();
  const auto selected = [&](Value value) -> Storage::Option<S64> {
    if (value.is_blob()) {
      cursor = start;
      return {};
    }

    return value.get_value();
  };

  const auto missing = [] { return Storage::Option<S64>(); };

  return field.visit(selected, missing);
}

auto Reader::Serial::read_blob() -> Storage::Option<View::Bytes> {
  const Count start = cursor;
  const auto field = read();
  const auto selected = [&](Value value) -> Storage::Option<View::Bytes> {
    if (!value.is_blob()) {
      cursor = start;
      return {};
    }

    return value.get_view();
  };

  const auto missing = [] { return Storage::Option<View::Bytes>(); };

  return field.visit(selected, missing);
}
