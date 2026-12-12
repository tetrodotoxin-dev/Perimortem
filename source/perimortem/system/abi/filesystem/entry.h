// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_FILESYSTEM_ENTRY_H
#define PERIMORTEM_SYSTEM_FILESYSTEM_ENTRY_H

#include "perimortem/system/abi/filesystem/view/path.h"

// Copies an observation while sharing its Path and successor with the list. Zero initialization
// produces a null entry. Use the entry functions to read the value.
typedef struct perimortem_filesystem_entry {
  alignas(8) U8 storage[(sizeof(perimortem_filesystem_view_path) + sizeof(void*) + 8) / 8 * 8];
} perimortem_filesystem_entry;

enum perimortem_filesystem_entry_kind {
  PERIMORTEM_FILESYSTEM_ENTRY_UNKNOWN,
  PERIMORTEM_FILESYSTEM_ENTRY_FILE,
  PERIMORTEM_FILESYSTEM_ENTRY_DIRECTORY,
  PERIMORTEM_FILESYSTEM_ENTRY_LINK,
  PERIMORTEM_FILESYSTEM_ENTRY_OTHER,
};

enum perimortem_filesystem_entry_failure_reason {
  PERIMORTEM_FILESYSTEM_ENTRY_MISSING = 0,
  PERIMORTEM_FILESYSTEM_ENTRY_HOST_ERROR = 1,
  PERIMORTEM_FILESYSTEM_ENTRY_UNSUPPORTED_HOST = 2,
  PERIMORTEM_FILESYSTEM_ENTRY_INVALID_ARGUMENT = 3,
};

typedef struct perimortem_filesystem_entry_failure {
  U8 reason;
  U32 native_code;
} perimortem_filesystem_entry_failure;

enum perimortem_filesystem_entry_result_kind {
  PERIMORTEM_FILESYSTEM_ENTRY_VALUE = 0,
  PERIMORTEM_FILESYSTEM_ENTRY_ERROR = 1,
};

typedef struct perimortem_filesystem_entry_result {
  union {
    perimortem_filesystem_entry value;
    perimortem_filesystem_entry_failure error;
  };

  U8 kind;
} perimortem_filesystem_entry_result;

// Observes a validated Path synchronously and shares its bytes with the returned entry. Inspection
// reports the final link itself. Missing covers an absent entry or a parent that is not a
// directory. Native errors carry the Windows last error or Linux errno. An empty Path reports
// InvalidArgument. InvalidArgument and UnsupportedHost have a native code of zero.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_entry_result perimortem_filesystem_entry_inspect(
    perimortem_filesystem_view_path path);

// Renames the entry at source to a vacant destination within the same filesystem. Returns zero on
// success and one on failure.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_entry_rename(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_entry_is_null(perimortem_filesystem_entry entry);

// A null entry returns an empty Path record and Unknown kind.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_view_path perimortem_filesystem_entry_get_path(
    perimortem_filesystem_entry entry);
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_entry_get_kind(perimortem_filesystem_entry entry);

// Copies the successor. Traversal stays at a null entry after reaching the end of the list.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_entry perimortem_filesystem_entry_get_next(perimortem_filesystem_entry entry);

#endif
