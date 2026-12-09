// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/algorithm/hash.hpp"

namespace Perimortem::Validation {

// TrackedValue counts each current object from construction through
// destruction. Map and Set tests use the same fixture so their lifetime checks
// measure policy behavior rather than differences between handwritten probes.
class TrackedValue {
 public:
  struct Counts {
    Count constructions = 0;
    Count destructions = 0;
  };

  TrackedValue(Count value, Counts& counts) : value(value), counts(&counts) {
    counts.constructions++;
  }

  TrackedValue(const TrackedValue& source) : value(source.value), counts(source.counts) {
    counts->constructions++;
  }

  TrackedValue(TrackedValue&& source) : value(source.value), counts(source.counts) {
    counts->constructions++;
  }

  ~TrackedValue() { counts->destructions++; }

  constexpr auto hash() const -> U64 { return Core::Algorithm::Hash(value).get_value(); }

  constexpr auto operator==(const TrackedValue& rhs) const -> Bool { return value == rhs.value; }

 private:
  Count value = 0;
  Counts* counts;
};

}  // namespace Perimortem::Validation
