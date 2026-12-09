// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"

namespace Perimortem::Core::Math {

// A half open interval stores its first index and element count. Its exclusive
// end must fit in `Count`, so its greatest value cannot be included in the
// interval.
struct Range {
  Count start = 0;
  Count size = 0;

  constexpr auto try_end() const -> Core::Storage::Option<Count> {
    if (size > Count(-1) - start) {
      return Core::Storage::Option<Count>();
    }

    return start + size;
  }

  constexpr auto is_empty() const -> Bool { return size == 0; }

  constexpr auto is_valid() const -> Bool { return Bool(try_end()); }

  constexpr auto has_overlap(Range other) const -> Bool {
    const Bool empty = is_empty();
    const Bool other_empty = other.is_empty();
    if (empty || other_empty) {
      return False;
    }

    auto value_visitor = [&](Count end) {
      auto value_visitor = [&](Count other_end) {
        return Bool(start < other_end && other.start < end);
      };

      auto none_visitor = []() { return False; };

      return other.try_end().visit(value_visitor, none_visitor);
    };

    auto none_visitor = []() { return False; };

    return try_end().visit(value_visitor, none_visitor);
  }

  // Expands the interval to include `index` while preserving every index it
  // already contains. An empty interval begins at `index`. `Count(-1)` cannot
  // be included because its exclusive end is not representable. False leaves
  // both bounds unchanged when the current interval or requested index is
  // invalid.
  constexpr auto include(Count index) -> Bool {
    auto value_visitor = [&](Count end) {
      if (index == Count(-1)) {
        return False;
      }

      if (is_empty()) {
        start = index;
        size = 1;
      } else if (index < start) {
        size = end - index;
        start = index;
      } else if (index >= end) {
        size = index - start + 1;
      }

      return True;
    };

    auto none_visitor = []() { return False; };

    return try_end().visit(value_visitor, none_visitor);
  }
};

}  // namespace Perimortem::Core::Math
