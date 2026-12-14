// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/writer/binary.h"

#include "perimortem/core/writer/binary.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_view_bytes view) -> View::Bytes {
  if (view.size == 0) {
    return View::Bytes();
  }

  return View::Bytes(view.data[0], view.size);
}

template <typename element_type, typename record_type>
static constexpr auto from_abi(record_type view) -> View::Vector<element_type> {
  if (view.size == 0) {
    return View::Vector<element_type>();
  }

  return View::Vector<element_type>(view.data[0], view.size);
}

template <Data::ByteOrder order, typename value_type>
static auto write_ordered(perimortem_binary_writer& state, value_type value) -> U8 {
  Writer::Binary<order> writer(Access::Bytes(state.destination.data[0], state.destination.size));

  writer.set_pointer(state.location);
  writer << value;
  state.location = writer.get_location();
  state.valid = writer.is_valid().value;
  return state.valid;
}

template <typename value_type>
static auto write(perimortem_binary_writer& state, value_type value) -> U8 {
  if (!state.valid) {
    return 0;
  }

  switch (state.order) {
  case PERIMORTEM_BYTE_ORDER_LITTLE:
    return write_ordered<Data::ByteOrder::Little>(state, value);
  case PERIMORTEM_BYTE_ORDER_BIG:
    return write_ordered<Data::ByteOrder::Big>(state, value);
  default:
    return write_ordered<Data::ByteOrder::Native>(state, value);
  }
}

auto perimortem_binary_writer_create(perimortem_access_bytes destination, U8 order)
    -> perimortem_binary_writer {
  const U8 valid = destination.data && order <= PERIMORTEM_BYTE_ORDER_NATIVE ? 1 : 0;
  return perimortem_binary_writer(destination, 0, valid, order);
}

auto perimortem_binary_writer_set_location(perimortem_binary_writer* writer, U64 location) -> void {
  const U64 size = writer->destination.size;
  writer->location = location < size ? location : size;
}

auto perimortem_binary_writer_get_location(const perimortem_binary_writer* writer) -> U64 {
  return writer->location;
}

auto perimortem_binary_writer_get_size(const perimortem_binary_writer* writer) -> U64 {
  return writer->destination.size;
}

auto perimortem_binary_writer_is_valid(const perimortem_binary_writer* writer) -> U8 {
  return writer->valid;
}

auto perimortem_binary_writer_get_view(const perimortem_binary_writer* writer)
    -> perimortem_view_bytes {
  if (writer->location == 0 || !writer->destination.data) {
    const View::Bytes empty;
    return perimortem_view_bytes(empty.get_data(), 0);
  }

  return perimortem_view_bytes(writer->destination.data, writer->location);
}

auto perimortem_binary_writer_write_u8(perimortem_binary_writer* writer, U8 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_u16(perimortem_binary_writer* writer, U16 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_u32(perimortem_binary_writer* writer, U32 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_u64(perimortem_binary_writer* writer, U64 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_s8(perimortem_binary_writer* writer, S8 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_s16(perimortem_binary_writer* writer, S16 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_s32(perimortem_binary_writer* writer, S32 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_s64(perimortem_binary_writer* writer, S64 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_r32(perimortem_binary_writer* writer, R32 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_r64(perimortem_binary_writer* writer, R64 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_binary_writer_write_bytes(
    perimortem_binary_writer* writer,
    perimortem_view_bytes value) -> U8 {
  return write(*writer, from_abi(value));
}

auto perimortem_binary_writer_write_vector_u8(
    perimortem_binary_writer* writer,
    perimortem_view_vector_u8 value) -> U8 {
  return write(*writer, from_abi<U8>(value));
}

auto perimortem_binary_writer_write_vector_u16(
    perimortem_binary_writer* writer,
    perimortem_view_vector_u16 value) -> U8 {
  return write(*writer, from_abi<U16>(value));
}

auto perimortem_binary_writer_write_vector_u32(
    perimortem_binary_writer* writer,
    perimortem_view_vector_u32 value) -> U8 {
  return write(*writer, from_abi<U32>(value));
}

auto perimortem_binary_writer_write_vector_u64(
    perimortem_binary_writer* writer,
    perimortem_view_vector_u64 value) -> U8 {
  return write(*writer, from_abi<U64>(value));
}

auto perimortem_binary_writer_write_vector_s8(
    perimortem_binary_writer* writer,
    perimortem_view_vector_s8 value) -> U8 {
  return write(*writer, from_abi<S8>(value));
}

auto perimortem_binary_writer_write_vector_s16(
    perimortem_binary_writer* writer,
    perimortem_view_vector_s16 value) -> U8 {
  return write(*writer, from_abi<S16>(value));
}

auto perimortem_binary_writer_write_vector_s32(
    perimortem_binary_writer* writer,
    perimortem_view_vector_s32 value) -> U8 {
  return write(*writer, from_abi<S32>(value));
}

auto perimortem_binary_writer_write_vector_s64(
    perimortem_binary_writer* writer,
    perimortem_view_vector_s64 value) -> U8 {
  return write(*writer, from_abi<S64>(value));
}
