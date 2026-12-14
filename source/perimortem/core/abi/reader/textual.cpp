// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/reader/textual.h"

#include "perimortem/core/reader/textual.hpp"

using namespace Perimortem::Core;

template <typename abi_type, typename native_type, typename value_type, typename... argument_types>
static auto read(
    perimortem_textual_reader& state,
    Storage::Option<value_type> (native_type::*operation)(argument_types...),
    argument_types... arguments) -> abi_type {
  const auto source = state.source;
  const auto view = source.size == 0 ? View::Bytes() : View::Bytes(source.data[0], source.size);
  native_type reader(view);

  reader.set_location(state.location);

  const auto value = (reader.*operation)(arguments...);
  const auto present = [&](value_type result) -> abi_type {
    state.location = reader.get_location();
    if constexpr (__is_same(value_type, Bool)) {
      return abi_type(result.value, 1);
    } else {
      return abi_type(result, 1);
    }
  };

  const auto absent = [] { return abi_type(); };

  return value.visit(present, absent);
}

auto perimortem_textual_reader_create(perimortem_view_bytes source) -> perimortem_textual_reader {
  return perimortem_textual_reader(source, 0);
}

auto perimortem_textual_reader_set_location(perimortem_textual_reader* reader, U64 location)
    -> void {
  reader->location = location;
}

auto perimortem_textual_reader_get_location(const perimortem_textual_reader* reader) -> U64 {
  return reader->location;
}

auto perimortem_textual_reader_get_size(const perimortem_textual_reader* reader) -> U64 {
  return reader->source.size;
}

auto perimortem_textual_reader_has_content(const perimortem_textual_reader* reader) -> U8 {
  return reader->location < reader->source.size;
}

auto perimortem_textual_reader_reset(perimortem_textual_reader* reader) -> void {
  reader->location = 0;
}

auto perimortem_textual_reader_read_byte(perimortem_textual_reader* reader)
    -> perimortem_option_u8 {
  return read<perimortem_option_u8>(*reader, &Reader::Textual::read_byte);
}

auto perimortem_textual_reader_read_flag(perimortem_textual_reader* reader)
    -> perimortem_option_u8 {
  return read<perimortem_option_u8>(*reader, &Reader::Textual::read_flag);
}

auto perimortem_textual_reader_read_unsigned(perimortem_textual_reader* reader, U8 radix)
    -> perimortem_option_u64 {
  return read<perimortem_option_u64>(*reader, &Reader::Textual::read_unsigned, radix);
}

auto perimortem_textual_reader_read_signed(perimortem_textual_reader* reader)
    -> perimortem_option_s64 {
  return read<perimortem_option_s64>(*reader, &Reader::Textual::read_signed);
}

auto perimortem_textual_reader_read_r32(perimortem_textual_reader* reader)
    -> perimortem_option_r32 {
  return read<perimortem_option_r32>(*reader, &Reader::Textual::read_r32);
}

auto perimortem_textual_reader_read_r64(perimortem_textual_reader* reader)
    -> perimortem_option_r64 {
  return read<perimortem_option_r64>(*reader, &Reader::Textual::read_r64);
}
