// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_PROCESS_LIBRARY_H
#define PERIMORTEM_SYSTEM_PROCESS_LIBRARY_H

#include "perimortem/memory/abi/container/resizable.h"
#include "perimortem/system/abi/filesystem/view/path.h"

// A successful open acquires one loader reference. Copies share that reference, and closing it
// invalidates every copy. Keep a reference open while its symbol addresses are in use.
typedef struct perimortem_process_library {
  void* handle;
} perimortem_process_library;

enum perimortem_process_library_result_kind {
  PERIMORTEM_PROCESS_LIBRARY_VALUE,
  PERIMORTEM_PROCESS_LIBRARY_ERROR,
  PERIMORTEM_PROCESS_LIBRARY_INVALID_ARGUMENT,
  PERIMORTEM_PROCESS_LIBRARY_OUTPUT_STORAGE,
};

typedef struct perimortem_process_library_result {
  union {
    perimortem_process_library value;
    perimortem_view_bytes error;
  };

  U8 kind;
} perimortem_process_library_result;

typedef struct perimortem_process_library_symbol_result {
  union {
    void* value;
    perimortem_view_bytes error;
  };

  U8 kind;
} perimortem_process_library_symbol_result;

// Acquires a reference independently of the Path. The loader diagnostic is copied to error_output
// only on failure. The error View lasts until that storage changes. OutputStorage means the
// diagnostic did not fit. An empty Path or missing storage callback reports InvalidArgument.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_process_library_result perimortem_process_library_open(
    perimortem_filesystem_view_path path,
    perimortem_resizable_bytes error_output);

// Looks up a symbol against a live reference. A zero initialized or closed record reports a loader
// error. A successful lookup can return a null address on hosts that allow it.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_process_library_symbol_result perimortem_process_library_symbol(
    perimortem_process_library library,
    perimortem_view_bytes name,
    perimortem_resizable_bytes error_output);

// Returns one when the reference is released or already clear. A failed close keeps the reference
// available for retry. The host may keep the module loaded after a successful close.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_process_library_close(perimortem_process_library* library);

#endif
