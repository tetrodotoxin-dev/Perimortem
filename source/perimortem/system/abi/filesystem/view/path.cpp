// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/filesystem/view/path.h"

#include "perimortem/system/filesystem/path.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;

static constexpr auto from_abi(perimortem_view_bytes bytes) -> View::Bytes {
  if (!bytes.data || bytes.size == 0) {
    return View::Bytes();
  }

  return View::Bytes(bytes.data[0], bytes.size);
}

class AbiPath final : public Filesystem::View::Path {
 public:
  // Accept a Path record only where the ABI caller supplies validated native bytes.
  explicit constexpr AbiPath(perimortem_view_bytes native)
      : Filesystem::View::Path(from_abi(native)) {}
};

static constexpr auto to_abi(View::Bytes bytes) -> perimortem_view_bytes {
  return perimortem_view_bytes(bytes.get_data(), bytes.get_size());
}

auto perimortem_filesystem_view_path_create(perimortem_view_bytes native)
    -> perimortem_filesystem_view_path {
  if (!native.data || native.size == 0) {
    return {};
  }

  return perimortem_filesystem_view_path(to_abi(from_abi(native)));
}

auto perimortem_filesystem_view_path_get_native(perimortem_filesystem_view_path path)
    -> perimortem_view_bytes {
  return to_abi(from_abi(path.native));
}

auto perimortem_filesystem_view_path_equal(
    perimortem_filesystem_view_path left,
    perimortem_filesystem_view_path right) -> U8 {
  const auto equal = from_abi(left.native) == from_abi(right.native);
  return equal.value;
}

auto perimortem_filesystem_view_path_get_root(perimortem_view_bytes native)
    -> perimortem_view_bytes {
  return to_abi(Filesystem::View::Path::get_root(from_abi(native)));
}

auto perimortem_filesystem_view_path_get_anchor(U8 index) -> perimortem_view_bytes {
  if (index >= Data::array_size(Filesystem::Path<>::anchor_prefixes)) {
    return to_abi(View::Bytes());
  }

  return to_abi(Filesystem::View::Path::get_anchor(index));
}

auto perimortem_filesystem_view_path_calculate_encode_size(perimortem_filesystem_view_path path)
    -> ABI_CONTRACT(Count, U64) {
  if (!path.native.data || path.native.size == 0) {
    return 0;
  }

  return AbiPath(path.native).calculate_encode_size();
}

auto perimortem_filesystem_view_path_encode(
    perimortem_filesystem_view_path path,
    perimortem_access_bytes destination) -> perimortem_option_view_bytes {
  if (!path.native.data || path.native.size == 0 || !destination.data) {
    return {};
  }

  const auto encoded =
      AbiPath(path.native).encode(Access::Bytes(*destination.data, destination.size));
  const auto available = [](View::Bytes value) {
    return perimortem_option_view_bytes(value.get_data(), value.get_size());
  };

  const auto missing = [] { return perimortem_option_view_bytes(); };

  return encoded.visit(available, missing);
}

auto perimortem_filesystem_view_path_get_name(perimortem_filesystem_view_path path)
    -> perimortem_view_bytes {
  if (!path.native.data || path.native.size == 0) {
    return to_abi(View::Bytes());
  }

  return to_abi(AbiPath(path.native).get_name());
}

auto perimortem_filesystem_view_path_get_extension(perimortem_filesystem_view_path path)
    -> perimortem_view_bytes {
  if (!path.native.data || path.native.size == 0) {
    return to_abi(View::Bytes());
  }

  return to_abi(AbiPath(path.native).get_extension());
}
