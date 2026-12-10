// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/view/path.hpp"

#include "perimortem/system/filesystem/path.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;

// Local separators keep Path's public headers independent of host spelling.
// Keep this value aligned with `filesystem/path.cpp`.

#ifdef TOOLCHAIN_WINDOWS

static constexpr U8 native_separator = '\\';

#else

static constexpr U8 native_separator = '/';

#endif

auto perimortem_filesystem_view_path_encode(
    perimortem_filesystem_view_path path,
    perimortem_access_bytes storage) -> perimortem_view_bytes {
  const Perimortem::Core::View::Bytes location(path.native);
  Access::Bytes destination(storage);
  U8 selected = U8(-1);
  Count selected_size = 0;

  // Several anchors can contain the same location. Keep the longest complete
  // prefix we can so encoding retains the most specific portable name. The
  // table order settles equal matches. `[root]` is checked last as a fallback
  // when it contains the location.
  for (const U8 index : Filesystem::Path<>::encoding_order) {
    const auto root = Filesystem::View::Path::get_anchor(index);
    const Count size = root.get_size();
    const Count location_size = location.get_size();
    if (size == 0 || size > location_size || size <= selected_size) {
      continue;
    }

    if (location.slice(0, size) != root) {
      continue;
    }

    // A byte prefix alone would encode a sibling such as `/tmp2` beneath
    // `/tmp`. A root ending in a separator already establishes the boundary.
    const U8 separator = native_separator;
    if (location_size > size && root[size - 1] != separator && location[size] != separator) {
      continue;
    }

    selected = index;
    selected_size = size;
  }

  if (selected == U8(-1)) {
    return {};
  }

  // Captured directories omit a trailing separator, while filesystem roots
  // keep theirs. The portable anchor contributes exactly one '/' in both cases.
  Count start = selected_size;
  if (location[start] == native_separator) {
    ++start;
  }

  const Count prefix_size = Filesystem::Path<>::anchor_prefixes[selected].key.get_size() + 1;
  const Count size = prefix_size + location.get_size() - start;
  if (size > destination.get_size()) {
    return {};
  }

  // Only write after the complete encoding fits, leaving an undersized buffer
  // unchanged. Caller supplied storage lets us reuse an existing buffer or
  // write directly into an Arena without allocating.
  //
  // Encoding produces a portable path for Perimortem APIs. C/C++ filesystem
  // calls use the native path instead, so this View needs no null terminator.
  U8* output = destination.get_data();
  Data::copy(output, Filesystem::Path<>::anchor_prefixes[selected].key.get_data(), prefix_size - 1);
  output[prefix_size - 1] = '/';
  for (Count index = start; index < location.get_size(); ++index) {
    output[prefix_size + index - start] =
        location[index] == native_separator ? U8('/') : location[index];
  }

  return destination.get_view().slice(0, size);
}

auto perimortem_filesystem_view_path_get_name(perimortem_filesystem_view_path path)
    -> perimortem_view_bytes {
  const Perimortem::Core::View::Bytes location(path.native);
  const Count root_size = Filesystem::View::Path::get_root(location).get_size();
  if (location.get_size() == root_size) {
    return {};
  }

  Count start = location.get_size();
  while (start > root_size && location[start - 1] != native_separator) {
    --start;
  }

  return location.slice(start);
}

auto perimortem_filesystem_view_path_get_extension(perimortem_filesystem_view_path path)
    -> perimortem_view_bytes {
  const Perimortem::Core::View::Bytes name(perimortem_filesystem_view_path_get_name(path));
  const Count size = name.get_size();
  for (Count index = size; index > 0; --index) {
    if (name[index - 1] == '.' && index > 1 && index < size) {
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
