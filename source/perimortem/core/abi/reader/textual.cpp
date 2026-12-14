// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/reader/textual.h"

#include "perimortem/core/reader/textual.hpp"

using namespace Perimortem::Core;

template <typename value_type, typename... argument_types>
static auto read(
    perimortem_textual_reader& state,
    value_type (Reader::Textual::*operation)(argument_types...),
    argument_types... arguments) -> value_type {
  if (state.location == PERIMORTEM_OPTION_COUNT_NONE) {
    return value_type();
  }

  const auto source = state.source;
  const auto view = source.size == 0 ? View::Bytes() : View::Bytes(source.data[0], source.size);
  Reader::Textual reader(view);

  reader.set_location(state.location);

  const auto value = (reader.*operation)(arguments...);
  const auto present = [](Count index) -> perimortem_option_count { return index; };

  const auto absent = [] { return PERIMORTEM_OPTION_COUNT_NONE; };

  state.location = reader.get_location().visit(present, absent);
  return value;
}

auto perimortem_textual_reader_create(perimortem_view_bytes source) -> perimortem_textual_reader {
  return perimortem_textual_reader(source, 0);
}

auto perimortem_textual_reader_set_location(perimortem_textual_reader* reader, U64 location)
    -> void {
  reader->location = location <= reader->source.size ? location : PERIMORTEM_OPTION_COUNT_NONE;
}

auto perimortem_textual_reader_get_location(const perimortem_textual_reader* reader)
    -> perimortem_option_count {
  return reader->location;
}

auto perimortem_textual_reader_get_size(const perimortem_textual_reader* reader) -> U64 {
  return reader->source.size;
}

auto perimortem_textual_reader_is_valid(const perimortem_textual_reader* reader) -> U8 {
  return reader->location != PERIMORTEM_OPTION_COUNT_NONE;
}

auto perimortem_textual_reader_has_content(const perimortem_textual_reader* reader) -> U8 {
  return reader->location < reader->source.size;
}

auto perimortem_textual_reader_reset(perimortem_textual_reader* reader) -> void {
  reader->location = 0;
}

auto perimortem_textual_reader_read_byte(perimortem_textual_reader* reader) -> U8 {
  return read(*reader, &Reader::Textual::read_byte);
}

auto perimortem_textual_reader_read_flag(perimortem_textual_reader* reader) -> U8 {
  return read(*reader, &Reader::Textual::read_flag).value;
}

auto perimortem_textual_reader_read_unsigned(perimortem_textual_reader* reader, U8 radix) -> U64 {
  return read(*reader, &Reader::Textual::read_unsigned, radix);
}

auto perimortem_textual_reader_read_signed(perimortem_textual_reader* reader) -> S64 {
  return read(*reader, &Reader::Textual::read_signed);
}

auto perimortem_textual_reader_read_r32(perimortem_textual_reader* reader) -> R32 {
  return read(*reader, &Reader::Textual::read_r32);
}

auto perimortem_textual_reader_read_r64(perimortem_textual_reader* reader) -> R64 {
  return read(*reader, &Reader::Textual::read_r64);
}
