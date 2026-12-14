// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/toolchain.hpp"

#include "perimortem/core/data.hpp"

namespace Perimortem::Core::View {
// Bytes provides allocation free read access to one contiguous range of arbitrary bytes without
// assigning them an explicit structure. Indexing and slicing never read outside the provided range
// with out of bounds indices returning zeros. `get_data` is the explicit escape for code that needs
// to optimize for speed by providing raw pointer access.
//
// Bytes does not extend the source storage lifetime. Relocating or releasing the referenced storage
// invalidates every View into it.
//
// The empty View uses a static zero byte as its address and has zero size.
class Bytes {
 public:
  using data_type = U8;
  using option_data_type = const U8;

  constexpr Bytes() = default;

  constexpr Bytes(const Bytes&) = default;

  template <Count extent>
  constexpr Bytes(const U8 (&source)[extent]) : data(source), size(extent) {}

  template <Count extent>
  constexpr Bytes(const U8 (&&)[extent]) = delete;

  // `source` begins one contiguous range containing `source_size` bytes. The caller keeps that
  // complete range accessible throughout use of the View.
  constexpr Bytes(const U8& source, Count source_size)
      : data(source_size == 0 ? &empty_byte : &source), size(source_size) {}

  constexpr Bytes(const U8&&, Count) = delete;

  Bytes(const char& source, Count source_size)
      : data(source_size == 0 ? &empty_byte : Core::Data::cast<const U8>(&source)),
        size(source_size) {}

  Bytes(const char&&, Count) = delete;

  constexpr auto operator==(const Bytes& other) const -> Bool {
    if (size != other.size) {
      return False;
    }

    for (Count index = 0; index < size; index++) {
      if (data[index] != other.data[index]) {
        return False;
      }
    }

    return True;
  }

  constexpr auto operator!=(const Bytes& other) const -> Bool { return !operator==(other); }

  constexpr auto operator[](Count index) const -> U8 { return index < size ? data[index] : U8(); }

  constexpr auto slice(Count start, Count requested_size = Count::max) const -> Bytes {
    if (start >= size) {
      return Bytes();
    }

    const Count available = size - start;
    const Count selected_size = requested_size < available ? requested_size : available;
    if (selected_size == 0) {
      return Bytes();
    }

    return Bytes(data[start], selected_size);
  }

  constexpr auto is_empty() const -> Bool { return size == 0; }

  constexpr auto get_size() const -> Count { return size; }

  constexpr auto get_data() const -> const U8* { return data; }

 private:
  static constexpr U8 empty_byte = 0;
  const U8* data = &empty_byte;
  Count size = 0;
};

static_assert(__is_standard_layout(Bytes));
static_assert(__is_trivially_copyable(Bytes));

}  // namespace Perimortem::Core::View
