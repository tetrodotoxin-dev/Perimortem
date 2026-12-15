// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/abi/encodings/base64.h"

#include "perimortem/core/data.hpp"
#include "perimortem/serialization/encodings/base64.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

static auto from_abi(perimortem_view_bytes source) -> View::Bytes {
  return source.size == 0 ? View::Bytes() : View::Bytes(source.data[0], source.size);
}

static auto to_abi(View::Bytes view) -> perimortem_option_view_bytes {
  return perimortem_option_view_bytes(view.get_data(), view.get_size());
}

auto perimortem_base64_encode(perimortem_arena* arena, perimortem_view_bytes source)
    -> perimortem_option_view_bytes {
  constexpr Count maximum_source = (Count::max / 4) * 3;
  if (!arena || (!source.data && source.size != 0) || source.size > maximum_source) {
    return {};
  }

  auto& destination = *Data::cast<Allocator::Arena>(arena);
  return to_abi(Encodings::Base64::encode(destination, from_abi(source)));
}

auto perimortem_base64_decode(perimortem_arena* arena, perimortem_view_bytes source)
    -> perimortem_option_view_bytes {
  if (!arena || (!source.data && source.size != 0) || source.size > Count::max) {
    return {};
  }

  auto& destination = *Data::cast<Allocator::Arena>(arena);
  const auto invalid = [] { return perimortem_option_view_bytes(); };

  return Encodings::Base64::decode(destination, from_abi(source)).visit(to_abi, invalid);
}
