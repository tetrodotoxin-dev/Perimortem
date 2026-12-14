// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_DIAGNOSTICS_LOG_H
#define PERIMORTEM_CORE_DIAGNOSTICS_LOG_H

#include "perimortem/core/abi/view/bytes.h"

enum perimortem_log_level {
  PERIMORTEM_LOG_DEBUG,
  PERIMORTEM_LOG_INFO,
  PERIMORTEM_LOG_WARNING,
  PERIMORTEM_LOG_ERROR,
  PERIMORTEM_LOG_FATAL,
};

// Source supplies the file, function and coordinates recorded with a message. An empty file omits
// source attribution.
typedef struct perimortem_log_source {
  perimortem_view_bytes file;
  perimortem_view_bytes function;
  ABI_CONTRACT(Count, U64) line;
  ABI_CONTRACT(Count, U64) column;
} perimortem_log_source;

// Selects a synchronous callback for the current thread and for Perimortem threads it starts. A
// null callback clears the sink. The caller keeps the callback and context available until all
// threads using that selection have replaced it or exited. The message and Source bytes are valid
// through the callback.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_log_set_sink(
    void (*callback)(
        void* context,
        U8 level,
        perimortem_view_bytes message,
        perimortem_log_source location),
    void* context);

// Sets this thread's threshold for values from `PERIMORTEM_LOG_DEBUG` through
// `PERIMORTEM_LOG_FATAL`. Other values keep the current threshold.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_log_set_level(U8 level);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_log_get_level(void);

// Sets the display name for this thread. Keep the name available until it is replaced or the thread
// exits. The current log file keeps its original name.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_log_set_thread_name(perimortem_view_bytes name);

// Submits a message and source to the thread's selected sink when the level meets its threshold.
// The message and source bytes are needed through the call. Unrecognized levels are ignored. Fatal
// terminates the process even when no sink is selected.
C_LINKAGE EXPORTED(PERIMORTEM) void
    perimortem_log_write(U8 level, perimortem_view_bytes message, perimortem_log_source location);

#endif
