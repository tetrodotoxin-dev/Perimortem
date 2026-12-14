// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_PROCESS_THREAD_H
#define PERIMORTEM_SYSTEM_PROCESS_THREAD_H

#include "perimortem/core/abi/view/bytes.h"

// Holds one live Thread after a successful start. Keep the record at its original address until
// joined. Join releases the handle and makes the record available for another start.
typedef struct perimortem_process_thread {
  alignas(8) U8 storage[16];
} perimortem_process_thread;

enum perimortem_process_thread_start_status {
  PERIMORTEM_PROCESS_THREAD_STARTED,
  PERIMORTEM_PROCESS_THREAD_HOST_REJECTED,
  PERIMORTEM_PROCESS_THREAD_INVALID_ARGUMENT,
};

// Reports the number of online logical processors. A host that cannot report a positive count
// supplies one. Process affinity and host quotas can reduce useful parallelism.
C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64) perimortem_process_thread_capacity(void);

// Starts one callback and constructs a Thread in unused destination storage. Startup copies name
// and inherits the current logger. Keep context available until the callback returns. A failed
// start leaves destination untouched. A missing callback or destination reports InvalidArgument.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_process_thread_start(
    perimortem_view_bytes name,
    void (*callback)(void* context),
    void* context,
    perimortem_process_thread* destination);

// Waits for the callback to finish and releases the thread. Call once for each successful start. A
// failed host wait terminates the process because the callback may still use its context.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_process_thread_join(
    perimortem_process_thread* thread);

#endif
