// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/process/library_c.h"

#include "perimortem/system/abi/process/library.h"

typedef struct ErrorStorage {
  U8 bytes[4096];
  Count capacity;
  Count size;
  Count requests;
} ErrorStorage;

static void clear_storage(void* context) {
  ErrorStorage* storage = context;
  storage->size = 0;
}

static Count get_size(const void* context) {
  const ErrorStorage* storage = context;
  return storage->size;
}

static perimortem_option_access_bytes resize(void* context, Count size) {
  ErrorStorage* storage = context;
  ++storage->requests;
  if (size > storage->capacity) {
    return (perimortem_option_access_bytes){0};
  }

  storage->size = size;
  return perimortem_access_bytes_create(storage->bytes, size);
}

U32 perimortem_validation_library(
    perimortem_filesystem_view_path path,
    perimortem_view_bytes symbol) {
  ErrorStorage storage = {.capacity = sizeof(storage.bytes)};

  const perimortem_resizable_bytes output = {&storage, resize, resize, get_size, clear_storage};

  perimortem_process_library_result opened = perimortem_process_library_open(path, output);
  if (opened.kind != PERIMORTEM_PROCESS_LIBRARY_VALUE) {
    return 1;
  }

  const perimortem_process_library_symbol_result found =
      perimortem_process_library_symbol(opened.value, symbol, output);
  const U8 clean_success =
      found.kind == PERIMORTEM_PROCESS_LIBRARY_VALUE && found.value && storage.requests == 0;
  const U8 closed = perimortem_process_library_close(&opened.value);
  const U8 closed_again = perimortem_process_library_close(&opened.value);
  if (!clean_success || !closed || !closed_again) {
    return 2;
  }

  const perimortem_process_library_symbol_result unavailable =
      perimortem_process_library_symbol(opened.value, symbol, output);
  if (unavailable.kind != PERIMORTEM_PROCESS_LIBRARY_ERROR ||
      unavailable.error.data != storage.bytes || unavailable.error.size == 0) {
    return 3;
  }

  return 0;
}

U32 perimortem_validation_library_missing(perimortem_filesystem_view_path path) {
  ErrorStorage storage = {.capacity = sizeof(storage.bytes)};

  const perimortem_resizable_bytes output = {&storage, resize, resize, get_size, clear_storage};

  const perimortem_process_library_result missing = perimortem_process_library_open(path, output);
  if (missing.kind != PERIMORTEM_PROCESS_LIBRARY_ERROR || missing.error.data != storage.bytes ||
      missing.error.size == 0) {
    return 1;
  }

  storage.capacity = 0;

  const perimortem_process_library_result rejected = perimortem_process_library_open(path, output);
  return rejected.kind == PERIMORTEM_PROCESS_LIBRARY_OUTPUT_STORAGE ? 0 : 2;
}
