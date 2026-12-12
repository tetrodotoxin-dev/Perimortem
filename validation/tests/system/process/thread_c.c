// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/process/thread_c.h"

#include "perimortem/system/abi/process/thread.h"

static void increment(void* context) {
  Count* count = context;
  ++*count;
}

U32 perimortem_validation_thread(void) {
  if (perimortem_process_thread_capacity() < 1) {
    return 1;
  }

  perimortem_process_thread thread = {.storage = {42}};

  const perimortem_view_bytes name = {nullptr, 0};

  const U8 invalid = perimortem_process_thread_start(name, nullptr, nullptr, &thread);
  if (invalid != PERIMORTEM_PROCESS_THREAD_INVALID_ARGUMENT || thread.storage[0] != 42) {
    return 2;
  }

  Count invocations = 0;
  for (Count index = 0; index < 2; ++index) {
    const U8 started = perimortem_process_thread_start(name, increment, &invocations, &thread);
    if (started != PERIMORTEM_PROCESS_THREAD_STARTED) {
      return 3;
    }

    perimortem_process_thread_join(&thread);
    if (invocations != index + 1) {
      return 4;
    }
  }

  return 0;
}
