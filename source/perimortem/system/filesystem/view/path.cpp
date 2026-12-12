// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/view/path.hpp"

#include "perimortem/system/filesystem/path.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;

#ifdef TOOLCHAIN_WINDOWS

static constexpr U8 host_separator = '\\';

#else

static constexpr U8 host_separator = '/';

#endif

class PathEncoding {
 public:
  Perimortem::Core::View::Bytes prefix;
  Perimortem::Core::View::Bytes suffix;
  auto get_size() const -> Count { return prefix.get_size() + 1 + suffix.get_size(); }
};

static auto select_anchor(Perimortem::Core::View::Bytes location) -> PathEncoding {
  const Count location_size = location.get_size();
  U8 selected = U8(-1);
  Count selected_size = 0;

  // Several anchors can contain the same location. Keep the longest complete prefix we can so
  // encoding retains the most specific portable name. The table order settles equal matches.
  // `[root]` is checked last as a fallback when it contains the location.
  for (const U8 index : Filesystem::Path<>::encoding_order) {
    const auto root = Filesystem::View::Path::get_anchor(index);
    const Count size = root.get_size();
    if (size == 0 || size > location_size || size <= selected_size) {
      continue;
    }

    if (location.slice(0, size) != root) {
      continue;
    }

    // A byte prefix alone would encode a sibling such as `/tmp2` beneath `/tmp`. A root ending in a
    // separator already establishes the boundary.
    const U8 separator = host_separator;
    if (location_size > size && root[size - 1] != separator && location[size] != separator) {
      continue;
    }

    selected = index;
    selected_size = size;
  }

  if (selected == U8(-1)) {
    selected = 0;
    selected_size = Filesystem::View::Path::get_root(location).get_size();
  }

  // Captured directories omit a trailing separator, while filesystem roots keep theirs. The
  // portable anchor contributes exactly one '/' in both cases.
  const Count start = selected_size + Count(location[selected_size] == host_separator);
  return PathEncoding(Filesystem::Path<>::anchor_prefixes[selected].key, location.slice(start));
}

auto Filesystem::View::Path::calculate_encode_size() const -> Count {
  const auto location = native.slice(0, native.get_size() - 1);
  const auto anchor = select_anchor(location);
  return anchor.get_size();
}

auto Filesystem::View::Path::encode(Access::Bytes destination) const
    -> Storage::Option<Perimortem::Core::View::Bytes> {
  const auto location = native.slice(0, native.get_size() - 1);
  const auto anchor = select_anchor(location);
  const Count size = anchor.get_size();
  if (size > destination.get_size()) {
    return {};
  }

  // Only write after the complete encoding fits, leaving an undersized buffer unchanged. Caller
  // supplied storage lets us reuse an existing buffer or write directly into an Arena without
  // allocating.
  //
  // Encoding produces a portable path for Perimortem APIs. C/C++ filesystem calls use the native
  // path instead, so this View needs no null terminator.
  U8* output = destination.get_data();
  Count start = anchor.prefix.get_size();
  Data::copy(output, anchor.prefix.get_data(), start);
  output[start++] = '/';

  for (Count index = 0; index < anchor.suffix.get_size(); ++index) {
    const U8 byte = anchor.suffix[index];
    output[start + index] = byte == host_separator ? U8('/') : byte;
  }

  return destination.get_view().slice(0, size);
}

auto Filesystem::View::Path::get_name() const -> Perimortem::Core::View::Bytes {
  const Count size = native.get_size() - 1;
  const Count root_size = get_root(native).get_size();
  Count start = size;
  while (start > root_size && native[start - 1] != host_separator) {
    --start;
  }

  return native.slice(start, size - start);
}

auto Filesystem::View::Path::get_extension() const -> Perimortem::Core::View::Bytes {
  const auto name = get_name();
  const Count size = name.get_size();
  for (Count index = size; index > 1; --index) {
    if (name[index - 1] == '.') {
      return name.slice(index);
    }
  }

  return {};
}

#ifdef TOOLCHAIN_WINDOWS

auto Filesystem::View::Path::get_root(Perimortem::Core::View::Bytes source)
    -> Perimortem::Core::View::Bytes {
  if (source.slice(0, 4) != "\\\\?\\"_view) {
    return {};
  }

  const Bool letter =
      (source[4] >= 'A' && source[4] <= 'Z') || (source[4] >= 'a' && source[4] <= 'z');
  if (letter && source[5] == ':' && source[6] == '\\') {
    return source.slice(0, 7);
  }

  return {};
}

#else

auto Filesystem::View::Path::get_root(Perimortem::Core::View::Bytes source)
    -> Perimortem::Core::View::Bytes {
  return source[0] == '/' ? source.slice(0, 1) : Perimortem::Core::View::Bytes();
}

#endif
