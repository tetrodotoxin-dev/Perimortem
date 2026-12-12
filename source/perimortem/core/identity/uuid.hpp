// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/toolchain.hpp"

namespace Perimortem::Core::Identity {
// Uuid represents a 128 bit identifier independently of its generation and text format. Generation
// and assignment policies determine what the identifier names and any uniqueness guarantees.
//
// All bit patterns are representable, including zero. Equality compares every bit. Ordering
// compares the unsigned high word before the low word. Default construction produces zero, and
// `is_set` tests for a nonzero value.
//
// Construction, copying and comparison support constant evaluation without allocating.
class Uuid {
 public:
  class Words {
   public:
    U64 high;
    U64 low;
  };

  constexpr Uuid() = default;
  constexpr Uuid(const Uuid&) = default;

  constexpr Uuid(U64 high, U64 low) : value(high, low) {}

  constexpr auto operator==(const Uuid& other) const -> Bool {
    return value.high == other.value.high && value.low == other.value.low;
  }

  constexpr auto operator!=(const Uuid& other) const -> Bool {
    return value.high != other.value.high || value.low != other.value.low;
  }

  constexpr auto operator<(const Uuid& other) const -> Bool {
    return value.high == other.value.high ? value.low < other.value.low
                                          : value.high < other.value.high;
  }

  constexpr auto get_value() const -> Words { return value; }

  constexpr auto is_set() const -> Bool { return value.high != 0 || value.low != 0; }

 private:
  Words value = Words();
};

static_assert(__is_standard_layout(Uuid));
static_assert(__is_trivially_copyable(Uuid));

}  // namespace Perimortem::Core::Identity
