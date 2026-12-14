// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/reader/serial.h"

#include "perimortem/core/reader/serial.hpp"

using namespace Perimortem::Core;

static auto to_abi(View::Bytes view) -> perimortem_option_view_bytes {
  return perimortem_option_view_bytes(view.get_data(), view.get_size());
}

static auto to_abi(Reader::Serial::Value value) -> perimortem_option_serial_value {
  if (value.is_blob()) {
    const auto blob = value.get_view();
    return perimortem_option_serial_value{
      .value = {.blob_size = blob.get_size(), .blob = blob.get_data()},
      .present = 1,
    };
  }

  return perimortem_option_serial_value{
    .value = {.blob_size = PERIMORTEM_OPTION_COUNT_NONE, .integer = value.get_value()},
    .present = 1,
  };
}

template <typename abi_type, typename native_type, typename value_type, typename... argument_types>
static auto read(
    perimortem_serial_reader& state,
    Storage::Option<value_type> (native_type::*operation)(argument_types...),
    argument_types... arguments) -> abi_type {
  const auto source = state.source;
  const auto view = source.size == 0 ? View::Bytes() : View::Bytes(source.data[0], source.size);
  native_type reader(view);

  reader.set_location(state.location);

  const auto value = (reader.*operation)(arguments...);
  const auto present = [&](value_type result) -> abi_type {
    state.location = reader.get_location();
    if constexpr (
        __is_same(value_type, View::Bytes) || __is_same(value_type, Reader::Serial::Value)) {
      return to_abi(result);
    } else {
      return abi_type(result, 1);
    }
  };

  const auto absent = [] { return abi_type(); };

  return value.visit(present, absent);
}

auto perimortem_serial_reader_create(perimortem_view_bytes source) -> perimortem_serial_reader {
  return perimortem_serial_reader(source, 0);
}

auto perimortem_serial_reader_set_location(perimortem_serial_reader* reader, U64 location) -> void {
  reader->location = location;
}

auto perimortem_serial_reader_get_location(const perimortem_serial_reader* reader) -> U64 {
  return reader->location;
}

auto perimortem_serial_reader_get_size(const perimortem_serial_reader* reader) -> U64 {
  return reader->source.size;
}

auto perimortem_serial_reader_has_content(const perimortem_serial_reader* reader) -> U8 {
  return reader->location < reader->source.size;
}

auto perimortem_serial_reader_reset(perimortem_serial_reader* reader) -> void {
  reader->location = 0;
}

auto perimortem_serial_reader_read(perimortem_serial_reader* reader)
    -> perimortem_option_serial_value {
  return read<perimortem_option_serial_value>(*reader, &Reader::Serial::read);
}

auto perimortem_serial_reader_read_value(perimortem_serial_reader* reader)
    -> perimortem_option_s64 {
  return read<perimortem_option_s64>(*reader, &Reader::Serial::read_value);
}

auto perimortem_serial_reader_read_blob(perimortem_serial_reader* reader)
    -> perimortem_option_view_bytes {
  return read<perimortem_option_view_bytes>(*reader, &Reader::Serial::read_blob);
}
