// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/filesystem/directory_c.h"

#include "perimortem/memory/abi/container/bytes.h"
#include "perimortem/system/abi/filesystem/directory.h"
#include "perimortem/system/abi/filesystem/path.h"

typedef struct ListStorage {
  alignas(8) U8 bytes[4096];
  Count size;
  Count remaining;
  perimortem_filesystem_view_path addition;
  U8 created;
  U8 refuse_empty;
} ListStorage;

static void clear_storage(void* context) {
  ListStorage* storage = context;
  storage->size = 0;
}

static Count get_size(const void* context) {
  const ListStorage* storage = context;
  return storage->size;
}

static perimortem_option_access_bytes resize(void* context, Count size) {
  ListStorage* storage = context;
  if (size > sizeof(storage->bytes) || (size && storage->remaining == 0) ||
      (size == 0 && storage->refuse_empty)) {
    return (perimortem_option_access_bytes){0};
  }

  if (size) {
    --storage->remaining;
    if (storage->addition.native.data) {
      storage->created = perimortem_filesystem_directory_create(storage->addition);
    }
  }

  for (Count index = storage->size; index < size; ++index) {
    storage->bytes[index] = 0;
  }

  storage->size = size;
  return perimortem_access_bytes_create(storage->bytes, size);
}

static perimortem_option_access_bytes resize_unaligned(void* context, Count size) {
  ListStorage* storage = context;
  if (size >= sizeof(storage->bytes)) {
    return (perimortem_option_access_bytes){0};
  }

  storage->size = size;
  return perimortem_access_bytes_create(storage->bytes + 1, size);
}

static U8 list_into_bytes(perimortem_filesystem_view_path path) {
  perimortem_allocator allocator = perimortem_allocator_arena();
  perimortem_bytes bytes;
  const U8 initialized = perimortem_bytes_initialize(&bytes, allocator);
  if (!initialized) {
    perimortem_allocator_destroy(&allocator);
    return 0;
  }

  const perimortem_resizable_bytes output = perimortem_bytes_get_resizable(&bytes);
  const perimortem_filesystem_directory_result listing =
      perimortem_filesystem_directory_list(path, output);
  U8 valid = 0;
  if (listing.kind == PERIMORTEM_FILESYSTEM_DIRECTORY_VALUE) {
    const perimortem_view_bytes stored = perimortem_bytes_get_view(&bytes);
    const perimortem_filesystem_view_path child =
        perimortem_filesystem_entry_get_path(listing.value);
    const CppSize offset = (CppSize)child.native.data - (CppSize)stored.data;
    valid =
        child.native.size != 0 && offset < stored.size && child.native.size <= stored.size - offset;
  }

  perimortem_bytes_destroy(&bytes);
  perimortem_allocator_destroy(&allocator);
  return valid;
}

U32 perimortem_validation_directory_list(perimortem_filesystem_view_path path) {
  ListStorage storage = {0};

  storage.remaining = 1;

  const perimortem_resizable_bytes output = {&storage, resize, resize, get_size, clear_storage};

  if (!perimortem_filesystem_directory_open_or_create(path)) {
    return 1;
  }

  const perimortem_filesystem_directory_result listing =
      perimortem_filesystem_directory_list(path, output);
  if (listing.kind != PERIMORTEM_FILESYSTEM_DIRECTORY_VALUE || storage.remaining) {
    return 2;
  }

  const perimortem_view_bytes parent = perimortem_filesystem_view_path_get_native(path);
  const U8 expected_name[] = {0xf0, 0x9f, 0x90, 0xa1, '.', 't', 'x', 't'};

  const perimortem_view_bytes expected = {expected_name, sizeof(expected_name)};

  Count files = 0;
  Count directories = 0;
  perimortem_filesystem_entry entry = listing.value;
  while (!perimortem_filesystem_entry_is_null(entry)) {
    const perimortem_filesystem_view_path child = perimortem_filesystem_entry_get_path(entry);
    const perimortem_view_bytes native = perimortem_filesystem_view_path_get_native(child);
    const perimortem_view_bytes prefix = perimortem_view_bytes_slice(native, 0, parent.size - 1);
    const perimortem_view_bytes root = perimortem_view_bytes_slice(parent, 0, parent.size - 1);
    const U8 same_parent = perimortem_view_bytes_equal(prefix, root);
    if (native.size <= parent.size || native.data[native.size - 1] != 0 || !same_parent) {
      return 3;
    }

    const U8 kind = perimortem_filesystem_entry_get_kind(entry);
    if (kind == PERIMORTEM_FILESYSTEM_ENTRY_DIRECTORY) {
      ++directories;
    } else {
      const perimortem_view_bytes name = perimortem_filesystem_view_path_get_name(child);
      const U8 same_name = perimortem_view_bytes_equal(name, expected);
      if (kind != PERIMORTEM_FILESYSTEM_ENTRY_FILE || !same_name) {
        return 4;
      }

      ++files;
    }

    if (directories + files > 3) {
      return 5;
    }

    entry = perimortem_filesystem_entry_get_next(entry);
  }

  const perimortem_filesystem_entry tail = perimortem_filesystem_entry_get_next(entry);
  const U8 at_end = perimortem_filesystem_entry_is_null(tail);
  if (directories != 2 || files != 1 || !at_end) {
    return 6;
  }

  if (!list_into_bytes(path)) {
    return 10;
  }

  const perimortem_filesystem_directory_result failed =
      perimortem_filesystem_directory_list(path, output);
  if (failed.kind != PERIMORTEM_FILESYSTEM_DIRECTORY_ERROR ||
      failed.error != PERIMORTEM_FILESYSTEM_DIRECTORY_OUTPUT_STORAGE || storage.size) {
    return 7;
  }

  perimortem_filesystem_path_global addition;
  perimortem_filesystem_path_global_copy(path, &addition);

  const U8 name[] = {'l', 'a', 't', 'e'};

  const perimortem_view_bytes suffix = {name, sizeof(name)};

  const U8 appended = perimortem_filesystem_path_global_append(&addition, suffix);
  if (!appended) {
    perimortem_filesystem_path_global_destroy(&addition);
    return 8;
  }

  storage.addition = perimortem_filesystem_path_global_get_view(&addition);
  storage.remaining = 1;

  const perimortem_filesystem_directory_result changed =
      perimortem_filesystem_directory_list(path, output);
  perimortem_filesystem_path_global_destroy(&addition);
  if (!storage.created || storage.remaining || storage.size ||
      changed.kind != PERIMORTEM_FILESYSTEM_DIRECTORY_ERROR ||
      changed.error != PERIMORTEM_FILESYSTEM_DIRECTORY_OUTPUT_STORAGE) {
    return 9;
  }

  const perimortem_resizable_bytes unaligned = {
    &storage, resize_unaligned, resize_unaligned, get_size, clear_storage};

  const perimortem_filesystem_directory_result rejected =
      perimortem_filesystem_directory_list(path, unaligned);
  if (rejected.kind != PERIMORTEM_FILESYSTEM_DIRECTORY_ERROR ||
      rejected.error != PERIMORTEM_FILESYSTEM_DIRECTORY_OUTPUT_STORAGE || storage.size) {
    return 11;
  }

  return 0;
}

U32 perimortem_validation_directory_null(perimortem_filesystem_view_path path) {
  ListStorage storage = {0};

  storage.remaining = 1;

  const perimortem_resizable_bytes incomplete = {&storage, resize, resize, get_size, 0};

  const perimortem_filesystem_directory_result invalid =
      perimortem_filesystem_directory_list(path, incomplete);
  if (invalid.kind != PERIMORTEM_FILESYSTEM_DIRECTORY_ERROR ||
      invalid.error != PERIMORTEM_FILESYSTEM_DIRECTORY_INVALID_ARGUMENT) {
    return 4;
  }

  const perimortem_resizable_bytes output = {&storage, resize, resize, get_size, clear_storage};

  const perimortem_filesystem_directory_result listing =
      perimortem_filesystem_directory_list(path, output);
  if (listing.kind != PERIMORTEM_FILESYSTEM_DIRECTORY_VALUE) {
    return 1;
  }

  const perimortem_filesystem_entry next = perimortem_filesystem_entry_get_next(listing.value);
  const U8 is_null = perimortem_filesystem_entry_is_null(listing.value);
  const U8 next_is_null = perimortem_filesystem_entry_is_null(next);
  if (!is_null || !next_is_null) {
    return 2;
  }

  storage.refuse_empty = 1;
  storage.size = 10;

  const perimortem_filesystem_directory_result cleared =
      perimortem_filesystem_directory_list(path, output);
  const U8 empty = perimortem_filesystem_entry_is_null(cleared.value);
  if (cleared.kind != PERIMORTEM_FILESYSTEM_DIRECTORY_VALUE || !empty || storage.size) {
    return 3;
  }

  return 0;
}

U32 perimortem_validation_entry_inspect(
    perimortem_filesystem_view_path path,
    perimortem_filesystem_view_path missing,
    U32 missing_code) {
  const perimortem_filesystem_entry_result inspected = perimortem_filesystem_entry_inspect(path);
  if (inspected.kind != PERIMORTEM_FILESYSTEM_ENTRY_VALUE) {
    return 1;
  }

  const perimortem_filesystem_view_path selected =
      perimortem_filesystem_entry_get_path(inspected.value);
  const U8 kind = perimortem_filesystem_entry_get_kind(inspected.value);
  const perimortem_filesystem_entry next = perimortem_filesystem_entry_get_next(inspected.value);
  const U8 next_is_null = perimortem_filesystem_entry_is_null(next);
  if (kind != PERIMORTEM_FILESYSTEM_ENTRY_FILE || selected.native.data != path.native.data ||
      selected.native.size != path.native.size || !next_is_null) {
    return 2;
  }

  const perimortem_filesystem_entry_result absent = perimortem_filesystem_entry_inspect(missing);
  if (absent.kind != PERIMORTEM_FILESYSTEM_ENTRY_ERROR ||
      absent.error.reason != PERIMORTEM_FILESYSTEM_ENTRY_MISSING ||
      absent.error.native_code != missing_code) {
    return 3;
  }

  const perimortem_filesystem_view_path empty = {0};

  const perimortem_filesystem_entry_result invalid = perimortem_filesystem_entry_inspect(empty);
  if (invalid.kind != PERIMORTEM_FILESYSTEM_ENTRY_ERROR ||
      invalid.error.reason != PERIMORTEM_FILESYSTEM_ENTRY_INVALID_ARGUMENT ||
      invalid.error.native_code != 0) {
    return 4;
  }

  return 0;
}

U32 perimortem_validation_directory_rename(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination) {
  if (perimortem_filesystem_entry_rename(source, destination) != 1) {
    return 1;
  }

  if (perimortem_filesystem_directory_remove(source) != 1) {
    return 2;
  }

  if (perimortem_filesystem_directory_remove(destination) != 0) {
    return 3;
  }

  if (perimortem_filesystem_entry_rename(source, destination) != 0) {
    return 4;
  }

  if (perimortem_filesystem_directory_remove(source) != 1) {
    return 5;
  }

  return 0;
}
