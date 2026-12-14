// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/writer/serial.h"

#include "perimortem/core/writer/serial.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_view_bytes view) -> View::Bytes {
  if (view.size == 0) {
    return View::Bytes();
  }

  return View::Bytes(view.data[0], view.size);
}

template <typename value_type>
static auto write(perimortem_serial_writer& state, value_type value) -> U8 {
  if (!state.valid) {
    return 0;
  }

  Writer::Serial writer(Access::Bytes(state.destination.data[0], state.destination.size));

  writer.set_pointer(state.location);
  writer << value;
  state.location = writer.get_location();
  state.valid = writer.is_valid().value;
  return state.valid;
}

auto perimortem_serial_writer_create(perimortem_access_bytes destination)
    -> perimortem_serial_writer {
  const U8 valid = destination.data ? 1 : 0;
  return perimortem_serial_writer(destination, 0, valid);
}

auto perimortem_serial_writer_set_location(perimortem_serial_writer* writer, U64 location) -> void {
  const U64 size = writer->destination.size;
  writer->location = location < size ? location : size;
}

auto perimortem_serial_writer_get_location(const perimortem_serial_writer* writer) -> U64 {
  return writer->location;
}

auto perimortem_serial_writer_get_size(const perimortem_serial_writer* writer) -> U64 {
  return writer->destination.size;
}

auto perimortem_serial_writer_is_valid(const perimortem_serial_writer* writer) -> U8 {
  return writer->valid;
}

auto perimortem_serial_writer_get_view(const perimortem_serial_writer* writer)
    -> perimortem_view_bytes {
  if (writer->location == 0 || !writer->destination.data) {
    const View::Bytes empty;
    return perimortem_view_bytes(empty.get_data(), 0);
  }

  return perimortem_view_bytes(writer->destination.data, writer->location);
}

auto perimortem_serial_writer_write_value(perimortem_serial_writer* writer, S64 value) -> U8 {
  return write(*writer, value);
}

auto perimortem_serial_writer_write_blob(
    perimortem_serial_writer* writer,
    perimortem_view_bytes value) -> U8 {
  return write(*writer, from_abi(value));
}
