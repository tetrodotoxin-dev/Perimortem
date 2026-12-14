// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/view/bytes.h"

#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_view_bytes view) -> View::Bytes {
  if (view.size == 0) {
    return View::Bytes();
  }

  return View::Bytes(view.data[0], view.size);
}

static constexpr auto to_abi(View::Bytes view) -> perimortem_view_bytes {
  return perimortem_view_bytes(view.get_data(), view.get_size());
}

auto perimortem_view_bytes_create(const U8* data, U64 size) -> perimortem_option_view_bytes {
  if (data == nullptr && size != 0) {
    return {};
  }

  const auto view = from_abi(perimortem_view_bytes(data, size));
  return perimortem_option_view_bytes(view.get_data(), view.get_size());
}

auto perimortem_view_bytes_from_c_string(const char* source, U64 capacity)
    -> perimortem_view_bytes {
  return to_abi(View::NullTerminated(source, capacity).get_view());
}

auto perimortem_view_bytes_get_data(perimortem_view_bytes view) -> const U8* {
  return from_abi(view).get_data();
}

auto perimortem_view_bytes_get_size(perimortem_view_bytes view) -> U64 {
  return from_abi(view).get_size();
}

auto perimortem_view_bytes_is_empty(perimortem_view_bytes view) -> U8 {
  return from_abi(view).is_empty().value;
}

auto perimortem_view_bytes_get(perimortem_view_bytes view, U64 index) -> U8 {
  return from_abi(view)[index];
}

auto perimortem_view_bytes_slice(perimortem_view_bytes view, U64 start, U64 size)
    -> perimortem_view_bytes {
  return to_abi(from_abi(view).slice(start, size));
}

auto perimortem_view_bytes_equal(perimortem_view_bytes left, perimortem_view_bytes right) -> U8 {
  const auto equal = from_abi(left) == from_abi(right);
  return equal.value;
}

auto perimortem_view_bytes_not_equal(perimortem_view_bytes left, perimortem_view_bytes right)
    -> U8 {
  const auto different = from_abi(left) != from_abi(right);
  return different.value;
}
