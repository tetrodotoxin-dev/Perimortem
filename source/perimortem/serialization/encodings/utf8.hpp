// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/storage/result.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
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
//
// Source bytes must remain unchanged while using the validated View. The codec
// preserves Unicode values without normalizing their spelling.
// UTF-16 ranges contain U16 values in host byte order. Byte order marks are
// preserved as ordinary Unicode values.
class Utf8 {
 public:
  enum class Failure : U8 { InvalidUtf16, InsufficientCapacity };

  Utf8() = delete;
  constexpr Utf8(const Utf8&) = default;
  constexpr Utf8(Utf8&&) = default;

  // Validates source without copying returning a typed View on success or None
  // on failure. The underlying View is reused so the code is always allocation
  // free.
  static constexpr auto decode(Core::View::Bytes source)
      -> Core::Storage::Option<Utf8> {
    // Keep validation constexpr so literals use the same rules as runtime
    // input. Leading bits select the sequence length. Only the first
    // continuation needs narrower bounds to exclude invalid scalar ranges.
    Count index = 0;
    while (index < source.get_size()) {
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

      // C2 excludes two byte spellings of ASCII. E0 and F0 exclude other
      // overlong spellings, ED excludes UTF-16 surrogates, and F4 stops at
      // U+10FFFF. Later continuations carry six unrestricted payload bits.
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

    return Utf8(source);
  }

  constexpr auto get_view() const -> Core::View::Bytes { return bytes; }
  // Counts Unicode scalars on demand. This is neither a byte count nor a count
  // of displayed characters. Leaving it uncached keeps Utf8 the size of Bytes.
  constexpr auto get_size() const -> Count {
    // Validation guarantees one leading byte per scalar, so counting bytes
    // without the 10 prefix avoids decoding their values again.
    Count size = 0;
    for (Count index = 0; index < bytes.get_size(); ++index) {
      size += (bytes[index] & 0xC0) != 0x80 ? Count(1) : Count(0);
    }

    return size;
  }

  constexpr auto is_empty() const -> Bool { return bytes.is_empty(); }

  // Returns UTF-16 text stored in arena until it resets. Nonempty results have
  // a trailing zero outside the View. Empty text does not allocate.
  EXPORTED(PERIMORTEM) auto to_utf16(Memory::Allocator::Arena& arena) const
      -> Core::View::Vector<U16>;

  // Measures the UTF-8 bytes needed for UTF-16 text, rejecting unpaired
  // surrogates without allocating.
  static EXPORTED(PERIMORTEM) auto utf8_size(Core::View::Vector<U16> source)
      -> Core::Storage::Option<Count>;

  // Writes UTF-16 text as UTF-8 into the supplied storage without allocating.
  // The returned Utf8 views exactly the written bytes without a terminator.
  // Source and destination must not overlap. Invalid text or insufficient
  // capacity leaves the destination unchanged.
  static EXPORTED(PERIMORTEM) auto from_utf16(
      Core::View::Vector<U16> source,
      Core::Access::Bytes destination) -> Core::Storage::Result<Utf8, Failure>;

 private:
  constexpr Utf8(Core::View::Bytes source) : bytes(source) {}

  Core::View::Bytes bytes;
};

}  // namespace Perimortem::Serialization::Encodings

// Validates literal UTF-8 during compilation and keeps its bytes in static
// storage. Malformed text is a compile error rather than a runtime result.
template <Perimortem::Core::View::NullTerminated::Literal source>
consteval auto operator""_utf8() -> Perimortem::Serialization::Encodings::Utf8 {
  constexpr auto decoded =
      Perimortem::Serialization::Encodings::Utf8::decode(source.get_view());
  static_assert(bool(decoded), "The _utf8 literal requires valid UTF-8.");

  const Perimortem::Serialization::Encodings::Utf8* selected = nullptr;
  const auto found = [&](const auto& text) { selected = &text; };
  const auto missing = [] {};
  decoded.visit(found, missing);
  return *selected;
}
