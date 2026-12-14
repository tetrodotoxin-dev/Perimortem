// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_SYNCHRONIZATION_MUTEX_H
#define PERIMORTEM_CORE_SYNCHRONIZATION_MUTEX_H

#include "toolchain/toolchain.h"

// Mutex serializes one critical section among threads in the same process. Initialize the record at
// its final address. Each thread uses that address until destruction because the host lock state
// lives inside the record.
typedef struct perimortem_mutex {
  alignas(16) U8 storage[64];
} perimortem_mutex;

// Begins the Mutex lifetime in unused storage. Host initialization failure terminates the process.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_mutex_initialize(perimortem_mutex* mutex);

// Waits until the Mutex is available. Pair each lock with one unlock on the same thread.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_mutex_lock(perimortem_mutex* mutex);

C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_mutex_unlock(perimortem_mutex* mutex);

// Ends the Mutex lifetime after all acquisitions and pending attempts have ended.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_mutex_destroy(perimortem_mutex* mutex);

#endif
