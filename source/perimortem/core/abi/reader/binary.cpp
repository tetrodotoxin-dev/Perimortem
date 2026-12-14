// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/reader/binary.h"

#include "perimortem/core/reader/binary.hpp"

using namespace Perimortem::Core;

static auto to_abi(View::Bytes view) -> perimortem_option_view_bytes {
  return perimortem_option_view_bytes(view.get_data(), view.get_size());
}

template <typename abi_type, typename native_type, typename value_type, typename... argument_types>
static auto read_ordered(
    perimortem_binary_reader& state,
    Storage::Option<value_type> (native_type::*operation)(argument_types...),
    argument_types... arguments) -> abi_type {
  const auto source = state.source;
  const auto view = source.size == 0 ? View::Bytes() : View::Bytes(source.data[0], source.size);
  native_type reader(view);

  reader.set_location(state.location);

  const auto value = (reader.*operation)(arguments...);
  const auto present = [&](value_type result) -> abi_type {
    state.location = reader.get_location();
    if constexpr (__is_same(value_type, View::Bytes)) {
      return to_abi(result);
    } else {
      return abi_type(result, 1);
    }
  };

  const auto absent = [] { return abi_type(); };

  return value.visit(present, absent);
}

template <typename abi_type, typename value_type, typename... argument_types>
static auto read(
    perimortem_binary_reader& reader,
    Storage::Option<value_type> (Reader::Binary<Data::ByteOrder::Little>::*little)(
        argument_types...),
    Storage::Option<value_type> (Reader::Binary<Data::ByteOrder::Big>::*big)(argument_types...),
    Storage::Option<value_type> (Reader::Binary<Data::ByteOrder::Native>::*native)(
        argument_types...),
    argument_types... arguments) -> abi_type {
  switch (reader.order) {
  case PERIMORTEM_BYTE_ORDER_LITTLE:
    return read_ordered<abi_type>(reader, little, arguments...);
  case PERIMORTEM_BYTE_ORDER_BIG:
    return read_ordered<abi_type>(reader, big, arguments...);
  case PERIMORTEM_BYTE_ORDER_NATIVE:
    return read_ordered<abi_type>(reader, native, arguments...);
  }

  return abi_type();
}

auto perimortem_binary_reader_create(perimortem_view_bytes source, U8 order)
    -> perimortem_binary_reader {
  return perimortem_binary_reader(source, 0, order);
}

auto perimortem_binary_reader_set_location(perimortem_binary_reader* reader, U64 location) -> void {
  reader->location = location;
}

auto perimortem_binary_reader_get_location(const perimortem_binary_reader* reader) -> U64 {
  return reader->location;
}

auto perimortem_binary_reader_get_size(const perimortem_binary_reader* reader) -> U64 {
  return reader->source.size;
}

auto perimortem_binary_reader_has_content(const perimortem_binary_reader* reader) -> U8 {
  return reader->location < reader->source.size;
}

auto perimortem_binary_reader_reset(perimortem_binary_reader* reader) -> void {
  reader->location = 0;
}

auto perimortem_binary_reader_read_u8(perimortem_binary_reader* reader) -> perimortem_option_u8 {
  return read<perimortem_option_u8>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_u8,
      &Reader::Binary<Data::ByteOrder::Big>::read_u8,
      &Reader::Binary<Data::ByteOrder::Native>::read_u8);
}

auto perimortem_binary_reader_read_u16(perimortem_binary_reader* reader) -> perimortem_option_u16 {
  return read<perimortem_option_u16>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_u16,
      &Reader::Binary<Data::ByteOrder::Big>::read_u16,
      &Reader::Binary<Data::ByteOrder::Native>::read_u16);
}

auto perimortem_binary_reader_read_u32(perimortem_binary_reader* reader) -> perimortem_option_u32 {
  return read<perimortem_option_u32>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_u32,
      &Reader::Binary<Data::ByteOrder::Big>::read_u32,
      &Reader::Binary<Data::ByteOrder::Native>::read_u32);
}

auto perimortem_binary_reader_read_u64(perimortem_binary_reader* reader) -> perimortem_option_u64 {
  return read<perimortem_option_u64>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_u64,
      &Reader::Binary<Data::ByteOrder::Big>::read_u64,
      &Reader::Binary<Data::ByteOrder::Native>::read_u64);
}

auto perimortem_binary_reader_read_s8(perimortem_binary_reader* reader) -> perimortem_option_s8 {
  return read<perimortem_option_s8>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_s8,
      &Reader::Binary<Data::ByteOrder::Big>::read_s8,
      &Reader::Binary<Data::ByteOrder::Native>::read_s8);
}

auto perimortem_binary_reader_read_s16(perimortem_binary_reader* reader) -> perimortem_option_s16 {
  return read<perimortem_option_s16>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_s16,
      &Reader::Binary<Data::ByteOrder::Big>::read_s16,
      &Reader::Binary<Data::ByteOrder::Native>::read_s16);
}

auto perimortem_binary_reader_read_s32(perimortem_binary_reader* reader) -> perimortem_option_s32 {
  return read<perimortem_option_s32>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_s32,
      &Reader::Binary<Data::ByteOrder::Big>::read_s32,
      &Reader::Binary<Data::ByteOrder::Native>::read_s32);
}

auto perimortem_binary_reader_read_s64(perimortem_binary_reader* reader) -> perimortem_option_s64 {
  return read<perimortem_option_s64>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_s64,
      &Reader::Binary<Data::ByteOrder::Big>::read_s64,
      &Reader::Binary<Data::ByteOrder::Native>::read_s64);
}

auto perimortem_binary_reader_read_r32(perimortem_binary_reader* reader) -> perimortem_option_r32 {
  return read<perimortem_option_r32>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_r32,
      &Reader::Binary<Data::ByteOrder::Big>::read_r32,
      &Reader::Binary<Data::ByteOrder::Native>::read_r32);
}

auto perimortem_binary_reader_read_r64(perimortem_binary_reader* reader) -> perimortem_option_r64 {
  return read<perimortem_option_r64>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_r64,
      &Reader::Binary<Data::ByteOrder::Big>::read_r64,
      &Reader::Binary<Data::ByteOrder::Native>::read_r64);
}

auto perimortem_binary_reader_read_bytes(perimortem_binary_reader* reader, U64 size)
    -> perimortem_option_view_bytes {
  return read<perimortem_option_view_bytes>(
      *reader, &Reader::Binary<Data::ByteOrder::Little>::read_bytes,
      &Reader::Binary<Data::ByteOrder::Big>::read_bytes,
      &Reader::Binary<Data::ByteOrder::Native>::read_bytes, Count(size));
}
