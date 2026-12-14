// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/abi/formats/uuid.h"

#include "perimortem/core/data.hpp"
#include "perimortem/serialization/formats/uuid.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Serialization;

template <Count size>
static auto deserialize(const U8* source, perimortem_uuid* result) -> U8 {
  const Storage::Bytes<size> text(source);
  const auto uuid = Formats::Uuid::deserialize(text);

  // The parser returns zero for both malformed input and the zero UUID.
  const Bool valid = uuid.is_set() ? True : Formats::Uuid::is_valid(text.get_view());
  if (!valid) {
    return 0;
  }

  const auto words = uuid.get_value();
  *result = perimortem_uuid(words.high, words.low);
  return 1;
}

auto perimortem_uuid_text_is_valid(perimortem_view_bytes source) -> U8 {
  if (!source.data || (source.size != 32 && source.size != 36)) {
    return 0;
  }

  return Formats::Uuid::is_valid(View::Bytes(source.data[0], source.size)).value;
}

auto perimortem_uuid_deserialize(perimortem_view_bytes source, perimortem_uuid* result) -> U8 {
  if (!source.data || !result) {
    return 0;
  }

  switch (source.size) {
  case 32:
    return deserialize<32>(source.data, result);
  case 36:
    return deserialize<36>(source.data, result);
  default:
    return 0;
  }
}

auto perimortem_uuid_deserialize_compact(
    const perimortem_compact_uuid_string* source,
    perimortem_uuid* result) -> U8 {
  return source && result ? deserialize<sizeof(source->data)>(source->data, result) : 0;
}

auto perimortem_uuid_deserialize_hyphenated(
    const perimortem_hyphenated_uuid_string* source,
    perimortem_uuid* result) -> U8 {
  return source && result ? deserialize<sizeof(source->data)>(source->data, result) : 0;
}

auto perimortem_uuid_serialize(perimortem_uuid source, perimortem_access_bytes destination)
    -> perimortem_option_view_bytes {
  constexpr Count size = sizeof(perimortem_hyphenated_uuid_string::data);
  if (!destination.data || destination.size < size) {
    return {};
  }

  const auto text = perimortem_uuid_serialize_hyphenated(source);
  Data::copy(destination.data, text.data, size);
  return perimortem_option_view_bytes(destination.data, size);
}

auto perimortem_uuid_serialize_hyphenated(perimortem_uuid source)
    -> perimortem_hyphenated_uuid_string {
  const auto text = Formats::Uuid::serialize(Identity::Uuid(source.high, source.low));
  return Data::bit_cast<perimortem_hyphenated_uuid_string>(text);
}
