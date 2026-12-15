// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/abi/stream/binary.h"

#include "perimortem/serialization/stream/binary.hpp"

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
static auto write(perimortem_binary_stream& stream, value_type value) -> U8 {
  if (!stream.valid) {
    return 0;
  }

  const Container::Resizable<Access::Bytes> output(
      &stream.output, resize, forgetful_resize, get_size, clear);
  const auto order = stream.order == PERIMORTEM_BYTE_ORDER_BIG      ? Data::ByteOrder::Big
                     : stream.order == PERIMORTEM_BYTE_ORDER_LITTLE ? Data::ByteOrder::Little
                                                                    : Data::ByteOrder::Native;
  Stream::Binary writer(output, order);

  writer << value;
  stream.valid = writer.is_valid().value;
  return stream.valid;
}

template <typename view_type, typename record_type>
static auto write_range(perimortem_binary_stream& stream, record_type value) -> U8 {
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

auto perimortem_binary_stream_create(perimortem_resizable_bytes output, U8 order)
    -> perimortem_binary_stream {
  const U8 valid = output.resize && output.forgetful_resize && output.get_size && output.clear &&
                           order <= PERIMORTEM_BYTE_ORDER_NATIVE
                       ? 1
                       : 0;
  return perimortem_binary_stream(output, valid, order);
}

auto perimortem_binary_stream_write_u8(perimortem_binary_stream* stream, U8 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_u16(perimortem_binary_stream* stream, U16 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_u32(perimortem_binary_stream* stream, U32 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_u64(perimortem_binary_stream* stream, U64 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_s8(perimortem_binary_stream* stream, S8 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_s16(perimortem_binary_stream* stream, S16 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_s32(perimortem_binary_stream* stream, S32 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_s64(perimortem_binary_stream* stream, S64 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_r32(perimortem_binary_stream* stream, R32 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_r64(perimortem_binary_stream* stream, R64 value) -> U8 {
  return write(*stream, value);
}

auto perimortem_binary_stream_write_bytes(
    perimortem_binary_stream* stream,
    perimortem_view_bytes value) -> U8 {
  return write_range<View::Bytes>(*stream, value);
}

auto perimortem_binary_stream_write_vector_u8(
    perimortem_binary_stream* stream,
    perimortem_view_vector_u8 value) -> U8 {
  return write_range<View::Vector<U8>>(*stream, value);
}

auto perimortem_binary_stream_write_vector_u16(
    perimortem_binary_stream* stream,
    perimortem_view_vector_u16 value) -> U8 {
  return write_range<View::Vector<U16>>(*stream, value);
}

auto perimortem_binary_stream_write_vector_u32(
    perimortem_binary_stream* stream,
    perimortem_view_vector_u32 value) -> U8 {
  return write_range<View::Vector<U32>>(*stream, value);
}

auto perimortem_binary_stream_write_vector_u64(
    perimortem_binary_stream* stream,
    perimortem_view_vector_u64 value) -> U8 {
  return write_range<View::Vector<U64>>(*stream, value);
}

auto perimortem_binary_stream_write_vector_s8(
    perimortem_binary_stream* stream,
    perimortem_view_vector_s8 value) -> U8 {
  return write_range<View::Vector<S8>>(*stream, value);
}

auto perimortem_binary_stream_write_vector_s16(
    perimortem_binary_stream* stream,
    perimortem_view_vector_s16 value) -> U8 {
  return write_range<View::Vector<S16>>(*stream, value);
}

auto perimortem_binary_stream_write_vector_s32(
    perimortem_binary_stream* stream,
    perimortem_view_vector_s32 value) -> U8 {
  return write_range<View::Vector<S32>>(*stream, value);
}

auto perimortem_binary_stream_write_vector_s64(
    perimortem_binary_stream* stream,
    perimortem_view_vector_s64 value) -> U8 {
  return write_range<View::Vector<S64>>(*stream, value);
}
