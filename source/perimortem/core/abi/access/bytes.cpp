// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/access/bytes.h"

#include "perimortem/core/access/bytes.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_access_bytes access) -> Access::Bytes {
  return Access::Bytes(*access.data, access.size);
}

static constexpr auto to_abi(Access::Bytes access) -> perimortem_access_bytes {
  return perimortem_access_bytes(access.get_data(), access.get_size());
}

auto perimortem_access_bytes_create(U8* data, Count size) -> perimortem_option_access_bytes {
  if (!data) {
    return {};
  }

  return perimortem_option_access_bytes(data, size);
}

auto perimortem_access_bytes_get_data(perimortem_access_bytes access) -> U8* {
  return from_abi(access).get_data();
}

auto perimortem_access_bytes_get_size(perimortem_access_bytes access) -> Count {
  return from_abi(access).get_size();
}

auto perimortem_access_bytes_is_empty(perimortem_access_bytes access) -> U8 {
  return from_abi(access).is_empty().value;
}

auto perimortem_access_bytes_get(perimortem_access_bytes access, Count index) -> U8* {
  const auto found = [](U8& byte) { return &byte; };

  const auto missing = []() -> U8* { return nullptr; };

  return from_abi(access)[index].visit(found, missing);
}

auto perimortem_access_bytes_slice(perimortem_access_bytes access, Count start, Count size)
    -> perimortem_access_bytes {
  return to_abi(from_abi(access).slice(start, size));
}

auto perimortem_access_bytes_get_view(perimortem_access_bytes access) -> perimortem_view_bytes {
  const auto view = from_abi(access).get_view();
  return perimortem_view_bytes(view.get_data(), view.get_size());
}
