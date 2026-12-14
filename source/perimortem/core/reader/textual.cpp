// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/reader/textual.hpp"

#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;

static constexpr U64 signed_maximum = U64(-1) >> 1;
static constexpr U64 signed_minimum_magnitude = signed_maximum + 1;
static constexpr S64 signed_minimum = S64(-9223372036854775807LL - 1);

static constexpr auto get_digit(U8 character) -> U8 {
  if (character >= '0' && character <= '9') {
    return character - '0';
  }

  if (character >= 'A' && character <= 'F') {
    return character - 'A' + 10;
  }

  if (character >= 'a' && character <= 'f') {
    return character - 'a' + 10;
  }

  return U8(-1);
}

static auto parse_unsigned(View::Bytes source, Count& cursor, U8 radix, U64 limit)
    -> Storage::Option<U64> {
  const Count source_size = source.get_size();
  if (radix < 2 || radix > 16 || cursor >= source_size) [[unlikely]] {
    return {};
  }

  const U8* data = source.get_data();
  const U8 first = get_digit(data[cursor]);
  if (first >= radix) [[unlikely]] {
    return {};
  }

  // The next digit must fit in the remainder when the prefix is at the quotient limit.
  const U64 quotient = limit / radix;
  const U64 remainder = limit % radix;
  U64 result = first;
  cursor++;
  while (cursor < source_size) {
    const U8 digit = get_digit(data[cursor]);
    if (digit >= radix) {
      break;
    }

    if (result > quotient || (result == quotient && digit > remainder)) [[unlikely]] {
      return {};
    }

    result = result * radix + digit;
    cursor++;
  }

  return result;
}

static auto skip_whitespace(View::Bytes source, Count& cursor) -> void {
  // Outer loop already does a bounds check so grab the raw pointer.
  auto text = source.get_data();
  while (cursor < source.get_size()) {
    U8 value = text[cursor];
    if (value != ' ' && value != '\n' && value != '\r' && value != '\t') {
      break;
    }

    cursor++;
  }
}

auto Reader::Textual::read_byte() -> Storage::Option<U8> {
  if (cursor >= source.get_size()) [[unlikely]] {
    return {};
  }

  return source[cursor++];
}

auto Reader::Textual::read_flag() -> Storage::Option<Bool> {
  Count index = cursor;
  skip_whitespace(source, index);
  if (index >= source.get_size()) [[unlikely]] {
    return {};
  }

  // Accept either case for the leading byte. The remaining bytes retain the canonical lowercase
  // spelling.
  switch (source[index]) {
  case 'T':
  case 't':
    if (source.slice(index + 1, 3) == "rue"_view) {
      cursor = index + Count(4);
      return True;
    }

    break;
  case 'F':
  case 'f':
    if (source.slice(index + 1, 4) == "alse"_view) {
      cursor = index + Count(5);
      return False;
    }

    break;
  }

  return {};
}

auto Reader::Textual::read_unsigned(U8 radix) -> Storage::Option<U64> {
  Count index = cursor;
  skip_whitespace(source, index);

  const auto number = parse_unsigned(source, index, radix, U64(-1));
  if (number) {
    cursor = index;
  }

  return number;
}

auto Reader::Textual::read_signed() -> Storage::Option<S64> {
  Count index = cursor;
  skip_whitespace(source, index);
  if (index >= source.get_size()) [[unlikely]] {
    return {};
  }

  Bool negative = source[index] == '-';
  if (negative) {
    ++index;
  }

  const U64 limit = negative ? signed_minimum_magnitude : signed_maximum;
  const auto number = parse_unsigned(source, index, 10, limit);
  const auto selected = [&](U64 magnitude) -> Storage::Option<S64> {
    cursor = index;
    if (magnitude == signed_minimum_magnitude) {
      return signed_minimum;
    }

    return negative ? -S64(magnitude) : S64(magnitude);
  };

  const auto missing = [] { return Storage::Option<S64>(); };

  return number.visit(selected, missing);
}

auto Reader::Textual::read_r32() -> Storage::Option<R32> {
  const Count start = cursor;
  const auto wide = read_r64();
  const auto narrow = [&](R64 real) -> Storage::Option<R32> {
    const R32 value = R32(real);
    const Bool finite = __builtin_isfinite(value);
    if (!finite || (real != 0 && value == 0)) [[unlikely]] {
      cursor = start;
      return {};
    }

    return value;
  };

  const auto missing = [] { return Storage::Option<R32>(); };

  return wide.visit(narrow, missing);
}

auto Reader::Textual::read_r64() -> Storage::Option<R64> {
  Count index = cursor;
  const Count end = source.get_size();
  const U8* data = source.get_data();
  skip_whitespace(source, index);
  if (index >= end) [[unlikely]] {
    return {};
  }

  Bool negative = False;
  if (data[index] == '-') {
    negative = True;
    ++index;
  }

  if (index == end) [[unlikely]] {
    return {};
  }

  const U8 first_digit = get_digit(data[index]);
  if (first_digit > 9) [[unlikely]] {
    return {};
  }

  R64 result = 0;
  Bool nonzero = False;
  while (index < end) {
    U8 digit = get_digit(data[index]);
    if (digit > 9) {
      break;
    }

    nonzero |= digit != 0;
    result = result * 10 + digit;
    if (!__builtin_isfinite(result)) [[unlikely]] {
      return {};
    }

    ++index;
  }

  if (index == end) [[unlikely]] {
    cursor = index;
    return negative ? -result : result;
  }

  // A decimal point ends the integer portion. Any later byte belongs to the next greedy read unless
  // it is another decimal digit.
  if (data[index] != '.') {
    cursor = index;
    return negative ? -result : result;
  }

  R64 fraction = 0.1;
  ++index;
  while (index < end) {
    U8 digit = get_digit(data[index]);
    if (digit > 9) {
      break;
    }

    nonzero |= digit != 0;
    result += R64(digit) * fraction;
    fraction *= 0.1;
    ++index;
  }

  if (nonzero && result == 0) [[unlikely]] {
    return {};
  }

  cursor = index;
  return negative ? -result : result;
}
