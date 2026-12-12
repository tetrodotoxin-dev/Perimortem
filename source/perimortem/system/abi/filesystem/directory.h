// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_FILESYSTEM_DIRECTORY_H
#define PERIMORTEM_SYSTEM_FILESYSTEM_DIRECTORY_H

#include "perimortem/memory/abi/container/resizable.h"
#include "perimortem/system/abi/filesystem/entry.h"

// Creates a directory at the supplied Path. Its parent must already exist.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_directory_create(perimortem_filesystem_view_path path);

// Creates a directory or accepts an existing direct directory at the supplied Path.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_directory_open_or_create(perimortem_filesystem_view_path path);

// Returns zero after removing an empty directory and one if the host refuses removal.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_directory_remove(perimortem_filesystem_view_path path);

enum perimortem_filesystem_directory_error {
  PERIMORTEM_FILESYSTEM_DIRECTORY_HOST_ERROR,
  PERIMORTEM_FILESYSTEM_DIRECTORY_UNSUPPORTED_HOST,
  PERIMORTEM_FILESYSTEM_DIRECTORY_INVALID_NAME,
  PERIMORTEM_FILESYSTEM_DIRECTORY_OUTPUT_STORAGE,
  PERIMORTEM_FILESYSTEM_DIRECTORY_INVALID_ARGUMENT,
};

enum perimortem_filesystem_directory_result_kind {
  PERIMORTEM_FILESYSTEM_DIRECTORY_VALUE,
  PERIMORTEM_FILESYSTEM_DIRECTORY_ERROR,
};

typedef struct perimortem_filesystem_directory_result {
  union {
    perimortem_filesystem_entry value;
    U8 error;
  };

  U8 kind;
} perimortem_filesystem_directory_result;

// Collects immediate children in host order in caller storage. An empty directory returns a null
// Entry value. Use storage aligned to eight bytes and keep the supplied Path separate. Reusing,
// moving or releasing output invalidates entries and their Paths.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_directory_result perimortem_filesystem_directory_list(
    perimortem_filesystem_view_path path,
    perimortem_resizable_bytes output);

#endif
