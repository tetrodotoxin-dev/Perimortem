// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_PROCESS_LIBRARY_H
#define PERIMORTEM_SYSTEM_PROCESS_LIBRARY_H

#include "perimortem/core/abi/storage/result.h"
#include "perimortem/memory/abi/container/resizable.h"
#include "perimortem/system/abi/filesystem/view/path.h"

// A successful open acquires one loader reference. Copies share that reference, and closing it
// invalidates every copy. Keep a reference open while its symbol addresses are in use.
typedef struct perimortem_process_library {
  void* handle;
} perimortem_process_library;

PERIMORTEM_DECLARE_RESULT(
    perimortem_process_library_result,
    perimortem_process_library,
    perimortem_view_bytes,
    PERIMORTEM_PROCESS_LIBRARY_VALUE = 0,
    PERIMORTEM_PROCESS_LIBRARY_ERROR = 1,
    PERIMORTEM_PROCESS_LIBRARY_INVALID_ARGUMENT = 2,
    PERIMORTEM_PROCESS_LIBRARY_OUTPUT_STORAGE = 3);

PERIMORTEM_DECLARE_RESULT_RECORD(
    perimortem_process_library_symbol_result,
    void*,
    perimortem_view_bytes);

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
