// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/encodings/utf8.hpp"

#include "perimortem/memory/managed/vector.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

// Utf8::decode already checked scalar boundaries, so conversion can read
// continuation bytes without another validation pass.
static auto next(View::Bytes source, Count& index) -> U32 {
  const U8 first = source[index++];
  if (first <= 0x7F) {
    return first;
  }

  Count tails = 1;
  U32 value = first & 0x1F;
  if (first >= 0xF0) {
    tails = 3;
    value = first & 0x07;
  } else if (first >= 0xE0) {
    tails = 2;
    value = first & 0x0F;
  }

  for (Count tail = 0; tail < tails; ++tail) {
    // Strip each 10 prefix and concatenate its six payload bits after the
    // leading byte's payload. Validation already established the byte count.
    value = (value << 6) | (source[index++] & 0x3F);
  }

  return value;
}

static auto utf16_size(View::Bytes source) -> Count {
  Count size = 0;
  Count index = 0;
  while (index < source.get_size()) {
    const U32 value = next(source, index);
    size += value <= 0xFFFF ? Count(1) : Count(2);
  }

  return size;
}

auto Encodings::Utf8::utf8_size(View::Vector<U16> source)
    -> Storage::Option<Count> {
  Count size = 0;
  Count index = 0;
  while (index < source.get_size()) {
    U32 value = source[index++];
    if (value >= 0xD800 && value <= 0xDBFF) {
      if (index == source.get_size()) {
        return {};
      }

      const U32 second = source[index++];
      if (second < 0xDC00 || second > 0xDFFF) {
        return {};
      }

      // Surrogates reserve two ranges of 1024 values. Their ten bit offsets
      // combine into a scalar above U+FFFF. Either half alone has no value.
      value = 0x10000 + ((value - 0xD800) << 10) + (second - 0xDC00);
    } else if (value >= 0xDC00 && value <= 0xDFFF) {
      return {};
    }

    Count width = 1;
    if (value > 0xFFFF) {
      width = 4;
    } else if (value > 0x7FF) {
      width = 3;
    } else if (value > 0x7F) {
      width = 2;
    }

    if (width > Count(-1) - size) {
      return {};
    }

    size += width;
  }

  return size;
}

auto Encodings::Utf8::to_utf16(Allocator::Arena& arena) const
    -> View::Vector<U16> {
  // Measure before reserving so the Arena needs one complete allocation and
  // no growth copies. Utf8 is already validated, so emission cannot fail.
  const Count size = utf16_size(bytes);
  if (size == 0) {
    return {};
  }

  Managed::Vector<U16> destination(arena);
  destination.resize(size + 1);

  Count input = 0;
  Count output = 0;
  U16* data = destination.get_access().get_data();
  while (input < bytes.get_size()) {
    const U32 value = next(bytes, input);
    if (value <= 0xFFFF) {
      data[output++] = U16(value);
    } else {
      // Removing 0x10000 leaves twenty bits, split
      // between a high surrogate and a low surrogate in that order.
      const U32 supplementary = value - 0x10000;
      data[output++] = U16(0xD800 + (supplementary >> 10));
      data[output++] = U16(0xDC00 + (supplementary & 0x3FF));
    }
  }

  // Foreign string APIs often require a terminator. Keep it outside the View
  // so embedded zeros and explicit lengths retain their ordinary meaning.
  data[size] = 0;
  return destination.get_view().slice(0, size);
}

auto Encodings::Utf8::from_utf16(
    View::Vector<U16> source,
    Access::Bytes destination) -> Storage::Result<Utf8, Failure> {
  const auto convert = [&](Count size) -> Storage::Result<Utf8, Failure> {
    if (size == 0) {
      return Utf8(View::Bytes());
    }

    if (size > destination.get_size()) {
      return Failure::InsufficientCapacity;
    }

    Count input = 0;
    Count output = 0;
    U8* data = destination.get_data();
    while (input < source.get_size()) {
      U32 value = source[input++];
      // The size pass validated every surrogate pair before writing began, so
      // this pass can consume the second half without another check.
      if (value >= 0xD800 && value <= 0xDBFF) {
        const U32 second = source[input++];
        value = 0x10000 + ((value - 0xD800) << 10) + (second - 0xDC00);
      }

      // Leading prefixes select one to four bytes. Each continuation holds
      // the next six bits. Choosing the smallest width prevents overlong UTF-8.
      if (value <= 0x7F) {
        data[output++] = U8(value);
      } else if (value <= 0x7FF) {
        data[output++] = U8(0xC0 | (value >> 6));
        data[output++] = U8(0x80 | (value & 0x3F));
      } else if (value <= 0xFFFF) {
        data[output++] = U8(0xE0 | (value >> 12));
        data[output++] = U8(0x80 | ((value >> 6) & 0x3F));
        data[output++] = U8(0x80 | (value & 0x3F));
      } else {
        data[output++] = U8(0xF0 | (value >> 18));
        data[output++] = U8(0x80 | ((value >> 12) & 0x3F));
        data[output++] = U8(0x80 | ((value >> 6) & 0x3F));
        data[output++] = U8(0x80 | (value & 0x3F));
      }
    }

    return Utf8(destination.get_view().slice(0, size));
  };

  const auto failed = []() -> Storage::Result<Utf8, Failure> {
    return Failure::InvalidUtf16;
  };

  // Validate every pair and the complete size before changing caller storage.
  // The second pass then writes directly, leaving output untouched on either
  // malformed input or insufficient capacity without a temporary allocation.
  return utf8_size(source).visit(convert, failed);
}
