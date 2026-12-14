// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/math/range.h"

#include "perimortem/core/math/range.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_range range) -> Math::Range {
  return Math::Range(range.start, range.size);
}

auto perimortem_range_try_end(perimortem_range range) -> perimortem_option_count {
  const auto present = [](Count end) -> perimortem_option_count { return end; };

  const auto absent = [] { return PERIMORTEM_OPTION_COUNT_NONE; };

  return from_abi(range).try_end().visit(present, absent);
}

auto perimortem_range_is_empty(perimortem_range range) -> U8 {
  return from_abi(range).is_empty().value;
}

auto perimortem_range_is_valid(perimortem_range range) -> U8 {
  return from_abi(range).is_valid().value;
}

auto perimortem_range_has_overlap(perimortem_range left, perimortem_range right) -> U8 {
  return from_abi(left).has_overlap(from_abi(right)).value;
}

auto perimortem_range_include(perimortem_range* range, U64 index) -> U8 {
  auto native = from_abi(*range);
  if (!native.include(index)) {
    return 0;
  }

  *range = perimortem_range(native.start, native.size);
  return 1;
}
