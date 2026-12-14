// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/writer/textual.h"

#include "perimortem/core/writer/textual.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_view_bytes view) -> View::Bytes {
  if (view.size == 0) {
    return View::Bytes();
  }

  return View::Bytes(view.data[0], view.size);
}

template <typename value_type>
static auto write(perimortem_textual_writer& state, value_type value) -> U8 {
  if (!state.valid) {
    return 0;
  }

  Writer::Textual writer(Access::Bytes(state.destination.data[0], state.destination.size));

  writer.set_pointer(state.location);
  writer << value;
  state.location = writer.get_location();
  state.valid = writer.is_valid().value;
  return state.valid;
}

auto perimortem_textual_writer_create(perimortem_access_bytes destination)
    -> perimortem_textual_writer {
  const U8 valid = destination.data ? 1 : 0;
  return perimortem_textual_writer(destination, 0, valid);
}

auto perimortem_textual_writer_set_location(perimortem_textual_writer* writer, U64 location)
    -> void {
  const U64 size = writer->destination.size;
  writer->location = location < size ? location : size;
}

auto perimortem_textual_writer_get_location(const perimortem_textual_writer* writer) -> U64 {
  return writer->location;
}

auto perimortem_textual_writer_get_size(const perimortem_textual_writer* writer) -> U64 {
  return writer->destination.size;
}

auto perimortem_textual_writer_is_valid(const perimortem_textual_writer* writer) -> U8 {
  return writer->valid;
}

auto perimortem_textual_writer_get_view(const perimortem_textual_writer* writer)
    -> perimortem_view_bytes {
  if (writer->location == 0 || !writer->destination.data) {
    const View::Bytes empty;
    return perimortem_view_bytes(empty.get_data(), 0);
  }

  return perimortem_view_bytes(writer->destination.data, writer->location);
}

auto perimortem_textual_writer_write_character(perimortem_textual_writer* writer, U8 value) -> U8 {
  return write(*writer, char(value));
}

auto perimortem_textual_writer_write_flag(perimortem_textual_writer* writer, U8 value) -> U8 {
  return write(*writer, Bool(value != 0));
}

auto perimortem_textual_writer_write_u8(perimortem_textual_writer* writer, U8 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_u16(perimortem_textual_writer* writer, U16 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_u32(perimortem_textual_writer* writer, U32 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_u64(perimortem_textual_writer* writer, U64 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_s8(perimortem_textual_writer* writer, S8 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_s16(perimortem_textual_writer* writer, S16 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_s32(perimortem_textual_writer* writer, S32 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_s64(perimortem_textual_writer* writer, S64 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_r32(perimortem_textual_writer* writer, R32 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_r64(perimortem_textual_writer* writer, R64 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_textual_writer_write_bytes(
    perimortem_textual_writer* writer,
    perimortem_view_bytes value) -> U8 {
  return write(*writer, from_abi(value));
}
