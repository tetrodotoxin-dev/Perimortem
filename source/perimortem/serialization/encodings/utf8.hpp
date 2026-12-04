// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/vector.hpp"
#include "perimortem/memory/allocator/arena.hpp"

namespace Perimortem::Serialization::Encodings {

// Converts a raw View::Bytes into a verified UTF-8 string. The conversion
// is allocation free and the resulting string remains a view.
//
// UTF-8 accepts Unicode scalar values including zero and noncharacters but
// rejects malformed or incomplete continuations.
//
// Perimortem APIs only accept UTF-8, but to improve interop with Windows a
// serialization layer is provided to and from UTF-16.
class Utf8 {
 public:
  Utf8() = delete;
  constexpr Utf8(const Utf8&) = default;
  constexpr Utf8(Utf8&&) = default;

  // Validates source without copying returning a typed View on success or None
  // on failure. The underlying View is reused so the code is always allocation
  // free.
  static constexpr auto decode(Core::View::Bytes source)
      -> Core::Storage::Option<Utf8> {
    Count index = 0;
    Count rune_count = 0;
    while (index < source.get_size()) {
      // Since the actual number of rendered characters in a UTF-8 string are
      // variable we need to keep track of each actual rune and use that as the
      // actual size of the string. The get the actual underlying size in bytes
      // callers can get the underlying view.
      rune_count++;

      const U8 first = source[index++];
      if (first <= 0x7F) {
        continue;
      }

      Count tails = 0;
      U8 minimum = 0x80;
      U8 maximum = 0xBF;
      if (first >= 0xC2 && first <= 0xDF) {
        tails = 1;
      } else if (first >= 0xE0 && first <= 0xEF) {
        tails = 2;
        if (first == 0xE0) {
          minimum = 0xA0;
        } else if (first == 0xED) {
          maximum = 0x9F;
        }
      } else if (first >= 0xF0 && first <= 0xF4) {
        tails = 3;
        if (first == 0xF0) {
          minimum = 0x90;
        } else if (first == 0xF4) {
          maximum = 0x8F;
        }
      } else {
        return {};
      }

      if (tails > source.get_size() - index) {
        return {};
      }

      // These bounds exclude overlong forms, surrogates and values above
      // U+10FFFF before reading the remaining continuation bytes.
      const U8 second = source[index++];
      if (second < minimum || second > maximum) {
        return {};
      }

      for (Count tail = 1; tail < tails; ++tail) {
        const U8 byte = source[index++];
        if (byte < 0x80 || byte > 0xBF) {
          return {};
        }
      }
    }

    return Utf8(source, rune_count);
  }

  constexpr auto get_view() const -> Core::View::Bytes { return bytes; }
  constexpr auto get_size() const -> Count { return size; }
  constexpr auto is_empty() const -> Bool { return bytes.is_empty(); }

  // Returns UTF-16 text stored in arena until it resets. Nonempty results have
  // a trailing zero outside the View. Empty text does not allocate.
  EXPORTED(PERIMORTEM) auto to_utf16(Memory::Allocator::Arena& arena) const
      -> Core::View::Vector<U16>;

  // Converts UTF-16 into arena, rejecting unpaired surrogates with None.
  // Nonempty results have a trailing zero outside their View and stay valid
  // until arena resets. Empty text does not allocate.
  static EXPORTED(PERIMORTEM) auto from_utf16(
      Memory::Allocator::Arena& arena,
      Core::View::Vector<U16> source) -> Core::Storage::Option<Utf8>;

 private:
  constexpr Utf8(Core::View::Bytes source, Count size)
      : bytes(source), size(size) {}

  Core::View::Bytes bytes;
  Count size;
};

}  // namespace Perimortem::Serialization::Encodings
