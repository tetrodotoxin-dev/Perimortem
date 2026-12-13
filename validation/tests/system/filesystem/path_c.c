// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/filesystem/path_c.h"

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

static U32 test_path_static(perimortem_view_bytes portable, perimortem_view_bytes native) {
  U8 small[] = {7};

  const perimortem_access_bytes insufficient = {small, sizeof(small)};

  const perimortem_filesystem_view_path failed =
      perimortem_filesystem_path_static_decode(portable, insufficient);
  if (failed.native.data || small[0] != 7) {
    return __LINE__;
  }

  U8 buffer[2048];
  const perimortem_access_bytes output = {buffer, sizeof(buffer)};

  const perimortem_filesystem_view_path path =
      perimortem_filesystem_path_static_decode(portable, output);
  const U8 matches = same(path.native, native);
  if (path.native.data != buffer || !matches || buffer[path.native.size - 1]) {
    return __LINE__;
  }

  return 0;
}

#ifdef TOOLCHAIN_WINDOWS

static U32 test_root_fallback(void) {
  U8 native[] = "\\\\?\\A:\\perimortem-encode-fallback";
  U8 drive = 'A';
  for (; drive <= 'Z'; ++drive) {
    U8 used = 0;
    for (U8 index = 0; index < 5; ++index) {
      const perimortem_view_bytes anchor = perimortem_filesystem_view_path_get_anchor(index);
      if (anchor.size > 4 && (anchor.data[4] == drive || anchor.data[4] == drive + ('a' - 'A'))) {
        used = 1;
        break;
      }
    }

    if (!used) {
      break;
    }
  }

  native[4] = drive;

  const perimortem_view_bytes bytes = {native, sizeof(native)};

  const perimortem_filesystem_view_path path = perimortem_filesystem_view_path_create(bytes);
  const U8 expected[] = "[root]:/perimortem-encode-fallback";
  const perimortem_view_bytes portable = {expected, sizeof(expected) - 1};

  U8 output[sizeof(expected) - 1];
  const perimortem_access_bytes destination = {output, sizeof(output)};

  if (perimortem_filesystem_view_path_calculate_encode_size(path) != sizeof(output)) {
    return __LINE__;
  }

  const perimortem_option_view_bytes result =
      perimortem_filesystem_view_path_encode(path, destination);
  const perimortem_view_bytes encoded = {result.data, result.size};

  const U8 matches = result.data && same(encoded, portable);
  if (!matches) {
    return __LINE__;
  }

  U8 decoded_storage[sizeof(native)];
  const perimortem_access_bytes decoded_output = {decoded_storage, sizeof(decoded_storage)};

  const perimortem_filesystem_view_path decoded =
      perimortem_filesystem_path_static_decode(encoded, decoded_output);
  const perimortem_view_bytes root = perimortem_filesystem_view_path_get_anchor(0);
  if (root.size != 7 || decoded.native.size != sizeof(native)) {
    return __LINE__;
  }

  native[4] = root.data[4];
  return same(decoded.native, bytes) ? 0 : __LINE__;
}

#endif

U32 perimortem_validation_path_c(perimortem_filesystem_view_path path) {
  const perimortem_filesystem_view_path view = perimortem_filesystem_view_path_create(path.native);
  const perimortem_view_bytes native = perimortem_filesystem_view_path_get_native(view);
  const perimortem_view_bytes root = perimortem_filesystem_view_path_get_root(native);
  const perimortem_view_bytes anchor = perimortem_filesystem_view_path_get_anchor(3);
  const U8 equal = perimortem_filesystem_view_path_equal(view, path);
  if (!equal || native.data != path.native.data || native.size != path.native.size ||
      root.data != native.data || !anchor.size) {
    return __LINE__;
  }

  const U8 expected[] = "🐡.txt";
  const perimortem_view_bytes name = perimortem_filesystem_view_path_get_name(path);
  const perimortem_view_bytes expected_name = {expected, sizeof(expected) - 1};

  if (!same(name, expected_name)) {
    return __LINE__;
  }

  const U8 extension[] = "txt";
  const perimortem_view_bytes expected_extension = {extension, sizeof(extension) - 1};

  if (!same(perimortem_filesystem_view_path_get_extension(path), expected_extension)) {
    return __LINE__;
  }

  if (path.native.data[path.native.size - 1] != 0) {
    return __LINE__;
  }

  U8 small[] = {7, 7, 7};

  const perimortem_access_bytes insufficient = {small, sizeof(small)};

  const perimortem_option_view_bytes failed =
      perimortem_filesystem_view_path_encode(path, insufficient);
  if (failed.data || failed.size) {
    return __LINE__;
  }

  for (Count index = 0; index < sizeof(small); ++index) {
    if (small[index] != 7) {
      return __LINE__;
    }
  }

  U8 encoded[2048];
  const Count size = perimortem_filesystem_view_path_calculate_encode_size(path);
  if (size < sizeof(expected) - 1 || size >= sizeof(encoded)) {
    return __LINE__;
  }

  const perimortem_access_bytes output = {encoded, size};

  encoded[size] = 0xa5;

  const perimortem_option_view_bytes portable =
      perimortem_filesystem_view_path_encode(path, output);
  if (!portable.data || portable.size != size || encoded[size] != 0xa5) {
    return __LINE__;
  }

  const perimortem_view_bytes suffix = {
    portable.data + portable.size - (sizeof(expected) - 1), sizeof(expected) - 1};

  if (!same(suffix, expected_name)) {
    return __LINE__;
  }

  for (Count index = 0; index < portable.size; ++index) {
    if (portable.data[index] == '\\') {
      return __LINE__;
    }
  }

#ifdef TOOLCHAIN_WINDOWS

  const U32 fallback_failure = test_root_fallback();
  if (fallback_failure) {
    return fallback_failure;
  }

#endif

  const perimortem_view_bytes source = {portable.data, portable.size};

  return test_path_static(source, path.native);
}

#define CHECK_PATH(record, decode_invalid, decode_valid, copy_path, check_allocator) \
  do {                                                                               \
    record path;                                                                     \
    record copy;                                                                     \
    record moved;                                                                    \
    if (decode_invalid) {                                                            \
      record##_destroy(&path);                                                       \
      return __LINE__;                                                               \
    }                                                                                \
    if (!decode_valid) {                                                             \
      return __LINE__;                                                               \
    }                                                                                \
    const perimortem_filesystem_view_path view = record##_get_view(&path);           \
    const U8 allocator_matches = check_allocator;                                    \
    copy_path;                                                                       \
    record##_move(&copy, &moved);                                                    \
    const U8 appended = record##_append(&moved, child);                              \
    const perimortem_view_bytes selected = record##_get_native(&moved);              \
    record##_detach(&moved, 1);                                                      \
    const U8 equal = record##_equal(&path, &moved);                                  \
    record##_assign(&moved, &path);                                                  \
    record##_move_assign(&path, &moved);                                             \
    record##_destroy(&path);                                                         \
    if (!equal || !appended || !allocator_matches ||                                 \
        selected.size != view.native.size + sizeof(child_text)) {                    \
      return __LINE__;                                                               \
    }                                                                                \
  } while (0)

static U32 check_path_owners(perimortem_arena* arena) {
  const U8 source_text[] = "[work]:/parent";
  const U8 child_text[] = "child";
  const perimortem_view_bytes source = {source_text, sizeof(source_text) - 1};

  const perimortem_view_bytes child = {child_text, sizeof(child_text) - 1};

  const perimortem_view_bytes invalid = {0, 0};

  CHECK_PATH(
      perimortem_filesystem_path_thread, perimortem_filesystem_path_thread_decode(invalid, &path),
      perimortem_filesystem_path_thread_decode(source, &path),
      perimortem_filesystem_path_thread_copy(view, &copy), 1);
  CHECK_PATH(
      perimortem_filesystem_path_global, perimortem_filesystem_path_global_decode(invalid, &path),
      perimortem_filesystem_path_global_decode(source, &path),
      perimortem_filesystem_path_global_copy(view, &copy), 1);
  CHECK_PATH(
      perimortem_filesystem_path_managed,
      perimortem_filesystem_path_managed_decode(invalid, arena, &path),
      perimortem_filesystem_path_managed_decode(source, arena, &path),
      perimortem_filesystem_path_managed_copy(view, arena, &copy),
      perimortem_filesystem_path_managed_get_arena(&path) == arena);

  return 0;
}

U32 perimortem_validation_path_owners(void) {
  perimortem_arena* arena = perimortem_arena_create();
  const U32 result = check_path_owners(arena);
  perimortem_arena_destroy(arena);
  return result;
}

#undef CHECK_PATH
