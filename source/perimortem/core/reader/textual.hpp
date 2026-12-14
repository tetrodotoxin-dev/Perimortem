// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"

namespace Perimortem::Core::Reader {
// Textual decodes bytes, flags and numbers in fixed notation from one read only byte range without
// allocating. Numeric and flag reads skip JSON whitespace, while `read_byte` consumes the next byte
// exactly. Each token consumes its longest accepted prefix, so adjacent numeric fields require a
// separator byte that is not a digit.
//
// Flags accept `true` and `false` with either case for the first letter. Unsigned integers accept
// radices from two through sixteen. Signed integers and Reals use decimal with an optional minus
// sign. Reals do not accept an exponent.
//
// A failed parse or conversion outside the return type's range returns None and preserves the
// cursor. A copy receives the same source and cursor, then advances independently.
class Textual {
 public:
  constexpr Textual(View::Bytes source) : source(source) {}

  constexpr Textual(const Textual& rhs) : source(rhs.source), cursor(rhs.cursor) {}

  // Selects the next byte to decode. Reads at or beyond the source size return None.
  constexpr auto set_location(Count location) -> void { cursor = location; }

  constexpr auto get_location() const -> Count { return cursor; }

  EXPORTED(PERIMORTEM) auto read_byte() -> Storage::Option<U8>;
  EXPORTED(PERIMORTEM) auto read_flag() -> Storage::Option<Bool>;

  // Reads one unsigned value using a radix from 2 through 16.
  EXPORTED(PERIMORTEM) auto read_unsigned(U8 radix = 10) -> Storage::Option<U64>;
  EXPORTED(PERIMORTEM) auto read_signed() -> Storage::Option<S64>;
  EXPORTED(PERIMORTEM) auto read_r32() -> Storage::Option<R32>;
  EXPORTED(PERIMORTEM) auto read_r64() -> Storage::Option<R64>;

  constexpr auto get_size() const -> Count { return source.get_size(); }

  constexpr auto has_content() const -> Bool { return cursor < source.get_size(); }

  constexpr auto reset() -> void { cursor = Count(0); }

 private:
  View::Bytes source = View::Bytes();

  Count cursor = 0;
};

}  // namespace Perimortem::Core::Reader
