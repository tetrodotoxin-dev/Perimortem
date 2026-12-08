// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/filesystem/path_c.h"

#include "perimortem/system/filesystem/path.h"
#include "perimortem/system/filesystem/view/path.h"

static U8 same(perimortem_view_bytes left, perimortem_view_bytes right) {
  if (left.size != right.size) {
    return 0;
  }

  for (Count index = 0; index < left.size; ++index) {
    if (left.data[index] != right.data[index]) {
      return 0;
    }
  }

  return 1;
}

U32 perimortem_validation_path_c(perimortem_filesystem_view_path path) {
  const U8 expected[] = "🐡.txt";
  const perimortem_view_bytes name =
      perimortem_filesystem_view_path_get_name(path);
  const perimortem_view_bytes expected_name = {expected, sizeof(expected) - 1};
  if (!same(name, expected_name)) {
    return __LINE__;
  }

  const U8 extension[] = "txt";
  const perimortem_view_bytes expected_extension = {
    extension, sizeof(extension) - 1};

  if (!same(
          perimortem_filesystem_view_path_get_extension(path),
          expected_extension)) {
    return __LINE__;
  }

  if (path.native.data[path.native.size] != 0) {
    return __LINE__;
  }

  U8 small[] = {7, 7, 7};
  const perimortem_access_bytes insufficient = {small, sizeof(small)};
  const perimortem_view_bytes failed =
      perimortem_filesystem_view_path_encode(path, insufficient);
  if (failed.data) {
    return __LINE__;
  }

  for (Count index = 0; index < sizeof(small); ++index) {
    if (small[index] != 7) {
      return __LINE__;
    }
  }

  U8 encoded[2048];
  const perimortem_access_bytes output = {encoded, sizeof(encoded)};
  const perimortem_view_bytes portable =
      perimortem_filesystem_view_path_encode(path, output);
  if (portable.size < sizeof(expected) - 1) {
    return __LINE__;
  }

  const perimortem_view_bytes suffix = {
    portable.data + portable.size - (sizeof(expected) - 1),
    sizeof(expected) - 1};

  if (!same(suffix, expected_name)) {
    return __LINE__;
  }

  for (Count index = 0; index < portable.size; ++index) {
    if (portable.data[index] == '\\') {
      return __LINE__;
    }
  }

  return 0;
}
