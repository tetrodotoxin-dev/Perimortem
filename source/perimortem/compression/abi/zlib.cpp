// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/compression/abi/zlib.h"

#include "perimortem/compression/deflate.hpp"
#include "perimortem/compression/inflation.hpp"

using namespace Perimortem::Compression;
using namespace Perimortem::Core;

static_assert(U8(Deflate::Level::None) == PERIMORTEM_DEFLATE_NONE);
static_assert(U8(Deflate::Level::Default) == PERIMORTEM_DEFLATE_DEFAULT);
static_assert(U8(Deflate::Level::Best) == PERIMORTEM_DEFLATE_BEST);

static auto valid_ranges(perimortem_view_bytes source, perimortem_access_bytes destination)
    -> Bool {
  return (source.data || source.size == 0) && source.size <= Count::max && destination.data &&
         destination.size <= Count::max;
}

static auto from_abi(perimortem_view_bytes source) -> View::Bytes {
  return source.size == 0 ? View::Bytes() : View::Bytes(source.data[0], source.size);
}

static auto to_abi(Storage::Option<Count> count) -> perimortem_option_count {
  const auto present = [](Count value) -> perimortem_option_count { return value; };

  const auto absent = [] { return PERIMORTEM_OPTION_COUNT_NONE; };

  return count.visit(present, absent);
}

auto perimortem_deflate_get_bound(U64 source_size) -> perimortem_option_count {
  if (source_size > Count::max) {
    return PERIMORTEM_OPTION_COUNT_NONE;
  }

  return to_abi(Deflate::get_bound(source_size));
}

auto perimortem_deflate(perimortem_view_bytes source, perimortem_access_bytes destination, U8 level)
    -> perimortem_option_count {
  if (!valid_ranges(source, destination)) {
    return PERIMORTEM_OPTION_COUNT_NONE;
  }

  return to_abi(
      Deflate::deflate(
          from_abi(source), Access::Bytes(destination.data[0], destination.size),
          Deflate::Level(level)));
}

auto perimortem_inflate(
    perimortem_view_bytes source,
    perimortem_access_bytes destination,
    U8 checksum_required) -> perimortem_option_count {
  if (!valid_ranges(source, destination)) {
    return PERIMORTEM_OPTION_COUNT_NONE;
  }

  return to_abi(
      Inflation::inflate(
          from_abi(source), Access::Bytes(destination.data[0], destination.size),
          Bool(checksum_required != 0)));
}
