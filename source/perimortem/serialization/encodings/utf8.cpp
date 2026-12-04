// # Tetrodotoxin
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

static auto decode_utf16(View::Vector<U16> source, Count& index, U32& value)
    -> Bool {
  const U16 first = source[index++];
  if (first < 0xD800 || first > 0xDFFF) {
    value = first;
    return True;
  }

  if (first > 0xDBFF || index == source.get_size()) {
    return False;
  }

  const U16 second = source[index++];
  if (second < 0xDC00 || second > 0xDFFF) {
    return False;
  }

  value = 0x10000 + ((U32(first) - 0xD800) << 10) + (U32(second) - 0xDC00);
  return True;
}

static auto utf8_size(View::Vector<U16> source) -> Storage::Option<Count> {
  Count size = 0;
  Count index = 0;
  U32 value = 0;
  while (index < source.get_size()) {
    const Bool decoded = decode_utf16(source, index, value);
    if (!decoded) {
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
      const U32 supplementary = value - 0x10000;
      data[output++] = U16(0xD800 + (supplementary >> 10));
      data[output++] = U16(0xDC00 + (supplementary & 0x3FF));
    }
  }

  data[size] = 0;
  return destination.get_view().slice(0, size);
}

auto Encodings::Utf8::from_utf16(
    Allocator::Arena& arena,
    View::Vector<U16> source) -> Storage::Option<Utf8> {
  const auto convert = [&](Count size) -> Storage::Option<Utf8> {
    if (size == 0) {
      return Utf8({}, 0);
    }

    if (size == Count(-1)) {
      return {};
    }

    auto destination = arena.allocate(size + 1);
    Count input = 0;
    Count output = 0;
    Count scalars = 0;
    U32 value = 0;
    U8* data = destination.get_data();
    while (input < source.get_size()) {
      decode_utf16(source, input, value);
      ++scalars;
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

    data[size] = 0;
    return Utf8(destination.get_view().slice(0, size), scalars);
  };

  const auto failed = []() -> Storage::Option<Utf8> { return {}; };
  return utf8_size(source).visit(convert, failed);
}
