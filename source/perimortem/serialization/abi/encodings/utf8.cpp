// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/abi/encodings/utf8.h"

#include "perimortem/core/data.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

static_assert(U8(Encodings::Utf8::Failure::InvalidUtf16) == PERIMORTEM_UTF8_INVALID_UTF16);
static_assert(
    U8(Encodings::Utf8::Failure::InsufficientCapacity) == PERIMORTEM_UTF8_INSUFFICIENT_CAPACITY);

static auto decode(perimortem_view_bytes source) -> Storage::Option<Encodings::Utf8> {
  if (source.size == 0) {
    return Encodings::Utf8::decode(View::Bytes());
  }

  if (!source.data || source.size > Count::max) {
    return {};
  }

  return Encodings::Utf8::decode(View::Bytes(source.data[0], source.size));
}

static auto from_abi(perimortem_view_vector_u16 source) -> View::Vector<U16> {
  return source.size == 0 ? View::Vector<U16>() : View::Vector<U16>(source.data[0], source.size);
}

static auto count_value(Count size) -> perimortem_option_count {
  return size;
}

static auto count_missing() -> perimortem_option_count {
  return PERIMORTEM_OPTION_COUNT_NONE;
}

auto perimortem_utf8_decode(perimortem_view_bytes source) -> perimortem_option_view_bytes {
  const auto valid = [](const Encodings::Utf8& text) {
    const auto bytes = text.get_view();
    return perimortem_option_view_bytes(bytes.get_data(), bytes.get_size());
  };

  const auto invalid = [] { return perimortem_option_view_bytes(); };

  return decode(source).visit(valid, invalid);
}

auto perimortem_utf8_get_size(perimortem_view_bytes source) -> perimortem_option_count {
  const auto valid = [](const Encodings::Utf8& text) -> perimortem_option_count {
    return text.get_size();
  };

  return decode(source).visit(valid, count_missing);
}

auto perimortem_utf8_to_utf16(perimortem_arena* arena, perimortem_view_bytes source)
    -> perimortem_view_vector_u16 {
  const auto absent = [] { return perimortem_view_vector_u16(nullptr, 1); };

  if (!arena) {
    return absent();
  }

  const auto convert = [arena](const Encodings::Utf8& text) {
    const auto words = text.to_utf16(*Data::cast<Allocator::Arena>(arena));
    return perimortem_view_vector_u16(words.get_data(), words.get_size());
  };

  return decode(source).visit(convert, absent);
}

auto perimortem_utf8_size(perimortem_view_vector_u16 source) -> perimortem_option_count {
  if ((!source.data && source.size != 0) || source.size > Count::max) {
    return count_missing();
  }

  return Encodings::Utf8::utf8_size(from_abi(source)).visit(count_value, count_missing);
}

auto perimortem_utf8_from_utf16(
    perimortem_view_vector_u16 source,
    perimortem_access_bytes destination) -> perimortem_utf8_result {
  const auto failed = [](Encodings::Utf8::Failure failure) {
    return perimortem_utf8_result{.error = U8(failure), .kind = PERIMORTEM_UTF8_ERROR};
  };

  if ((!source.data && source.size != 0) || source.size > Count::max) {
    return failed(Encodings::Utf8::Failure::InvalidUtf16);
  }

  if (!destination.data || destination.size > Count::max) {
    return failed(Encodings::Utf8::Failure::InsufficientCapacity);
  }

  const auto valid = [](const Encodings::Utf8& text) {
    const auto bytes = text.get_view();
    return perimortem_utf8_result{
      .value = perimortem_view_bytes(bytes.get_data(), bytes.get_size()),
      .kind = PERIMORTEM_UTF8_VALUE};
  };

  return Encodings::Utf8::from_utf16(
             from_abi(source), Access::Bytes(*destination.data, destination.size))
      .visit(valid, failed);
}
