// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/writer/serial.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/math/scalar.hpp"

using namespace Perimortem::Core;

constexpr auto native_endian = Data::ByteOrder::Native;
constexpr auto stream_endian = Data::ByteOrder::Little;

constexpr auto negate_flag = 0x10;
constexpr auto blob_flag = 0x20;

static constexpr auto encoding_size(U64 magnitude) -> Count {
  if (magnitude <= U8(-1)) {
    return 1;
  }

  if (magnitude <= U16(-1)) {
    return 2;
  }

  if (magnitude <= U32(-1)) {
    return 4;
  }

  return 8;
}

// Both field types store a magnitude immediately after the type byte. Callers reserve the entire
// field before writing its header so a short destination leaves the stream intact.
static auto write_header(U8* data, U64 magnitude, Count payload_size, U8 flags) -> void {
  data[0] = U8(payload_size | flags);
  data++;
  switch (payload_size) {
  case 1:
    data[0] = U8(magnitude);
    break;
  case 2:
    Data::copy(data, Data::ensure_endian<native_endian, stream_endian>(U16(magnitude)));
    break;
  case 4:
    Data::copy(data, Data::ensure_endian<native_endian, stream_endian>(U32(magnitude)));
    break;
  case 8:
    Data::copy(data, Data::ensure_endian<native_endian, stream_endian>(magnitude));
    break;
  }
}

static auto write_value(Access::Bytes target, Count& cursor, S64 value) -> Bool {
  const U64 magnitude = Math::Scalar::magnitude<U64>(value);
  const Count payload_size = encoding_size(magnitude);
  const Count header_size = 1 + payload_size;
  const Count target_size = target.get_size();
  if (cursor > target_size || header_size > target_size - cursor) [[unlikely]] {
    return False;
  }

  const U8 flags = value < 0 ? negate_flag : 0;
  write_header(target.get_data() + cursor, magnitude, payload_size, flags);
  cursor += header_size;
  return True;
}

static auto write_blob(Access::Bytes target, Count& cursor, View::Bytes source) -> Bool {
  constexpr U64 signed_maximum = U64(-1) >> 1;
  const Count source_size = source.get_size();
  if (source_size > signed_maximum) {
    return False;
  }

  const Count payload_size = encoding_size(source_size);
  const Count header_size = 1 + payload_size;
  const Count target_size = target.get_size();
  if (cursor > target_size || header_size > target_size - cursor ||
      source_size > target_size - cursor - header_size) {
    return False;
  }

  auto data = target.get_data() + cursor;
  write_header(data, source_size, payload_size, blob_flag);
  Data::copy(data + header_size, source.get_data(), source_size);
  cursor += header_size + source_size;
  return True;
}

auto Writer::Serial::set_pointer(Count location) -> void {
  cursor = location < source.get_size() ? location : source.get_size();
}

auto Writer::Serial::operator<<(const S64 value) -> Writer::Serial& {
  if (valid_state) {
    valid_state = write_value(source, cursor, value);
  }

  return *this;
}

auto Writer::Serial::operator<<(const View::Bytes blob) -> Writer::Serial& {
  if (valid_state) {
    valid_state = write_blob(source, cursor, blob);
  }

  return *this;
}
