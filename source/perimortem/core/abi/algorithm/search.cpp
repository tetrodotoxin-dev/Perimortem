// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/algorithm/search.h"

#include "perimortem/core/algorithm/search.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_view_bytes bytes) -> View::Bytes {
  if (bytes.size == 0) {
    return View::Bytes();
  }

  return View::Bytes(bytes.data[0], bytes.size);
}

static constexpr auto to_abi(Storage::Option<Count> match) -> perimortem_option_count {
  const auto found = [](Count index) -> perimortem_option_count { return index; };

  const auto missing = [] { return PERIMORTEM_OPTION_COUNT_NONE; };

  return match.visit(found, missing);
}

auto perimortem_search_match_bytes(perimortem_view_bytes source, perimortem_view_bytes query)
    -> perimortem_option_count {
  return to_abi(Algorithm::Search::match(from_abi(source), from_abi(query)));
}

auto perimortem_search_match_byte(perimortem_view_bytes source, U8 query)
    -> perimortem_option_count {
  return to_abi(Algorithm::Search::match(from_abi(source), query));
}
