// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/abi/stream/textual.h"

#include "perimortem/serialization/stream/textual.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

static auto clear(void* context) -> void {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  output.clear(output.context);
}

static auto get_size(const void* context) -> Count {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  return output.get_size(output.context);
}

static auto resize(void* context, Count size) -> Storage::Option<Access::Bytes> {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  const auto storage = output.resize(output.context, size);
  if (!storage.data || storage.size != size) {
    return {};
  }

  return Access::Bytes(storage.data[0], size);
}

static auto forgetful_resize(void* context, Count size) -> Storage::Option<Access::Bytes> {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  const auto storage = output.forgetful_resize(output.context, size);
  if (!storage.data || storage.size != size) {
    return {};
  }

  return Access::Bytes(storage.data[0], size);
}

template <typename value_type>
static auto write(perimortem_textual_stream& stream, value_type value) -> U8 {
  if (!stream.valid) {
    return 0;
  }

  const Container::Resizable<Access::Bytes> output(
      &stream.output, resize, forgetful_resize, get_size, clear);
  Stream::Textual writer(output);

  writer << value;
  stream.valid = writer.is_valid().value;
  return stream.valid;
}

template <typename view_type, typename record_type>
static auto write_range(perimortem_textual_stream& stream, record_type value) -> U8 {
  if (!stream.valid) {
    return 0;
  }

  if (value.size == 0) {
    return 1;
  }

  if (!value.data || value.size > Count::max) {
    stream.valid = 0;
    return 0;
  }

  return write(stream, view_type(value.data[0], value.size));
}

auto perimortem_textual_stream_create(perimortem_resizable_bytes output)
    -> perimortem_textual_stream {
  const U8 valid =
      output.resize && output.forgetful_resize && output.get_size && output.clear ? 1 : 0;
  return perimortem_textual_stream(output, valid);
}

auto perimortem_textual_stream_write_flag(perimortem_textual_stream* stream, U8 value) -> U8 {
  return write(*stream, Bool(value != 0));
}

auto perimortem_textual_stream_write_u8(perimortem_textual_stream* stream, U8 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_u16(perimortem_textual_stream* stream, U16 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_u32(perimortem_textual_stream* stream, U32 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_u64(perimortem_textual_stream* stream, U64 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_s8(perimortem_textual_stream* stream, S8 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_s16(perimortem_textual_stream* stream, S16 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_s32(perimortem_textual_stream* stream, S32 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_s64(perimortem_textual_stream* stream, S64 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_r32(perimortem_textual_stream* stream, R32 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_r64(perimortem_textual_stream* stream, R64 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_textual_stream_write_bytes(
    perimortem_textual_stream* stream,
    perimortem_view_bytes value) -> U8 {
  return write_range<View::Bytes>(*stream, value);
}
