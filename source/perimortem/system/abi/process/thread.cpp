// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/process/thread.h"

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/system/process/thread.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;

static_assert(sizeof(perimortem_process_thread) == sizeof(Process::Thread));
static_assert(alignof(perimortem_process_thread) == alignof(Process::Thread));

auto perimortem_process_thread_capacity() -> Count {
  return Process::Thread::capacity();
}

auto perimortem_process_thread_start(
    perimortem_view_bytes name,
    void (*callback)(void* context),
    void* context,
    perimortem_process_thread* destination) -> U8 {
  if (!callback || !destination || (name.size != 0 && !name.data)) {
    return PERIMORTEM_PROCESS_THREAD_INVALID_ARGUMENT;
  }

  const auto started = [&](Process::Thread& thread) -> U8 {
    const auto take = [&] { return Process::Thread(Data::take(thread)); };

    Toolchain::Memory::Lifetime::construct<Process::Thread>(destination->storage, take);
    return PERIMORTEM_PROCESS_THREAD_STARTED;
  };

  const auto rejected = [](Process::Thread::StartFailure) -> U8 {
    return PERIMORTEM_PROCESS_THREAD_HOST_REJECTED;
  };

  const auto label = name.size == 0 ? View::Bytes() : View::Bytes(name.data[0], name.size);
  return Process::Thread::start(label, *callback, context).visit(started, rejected);
}

auto perimortem_process_thread_join(perimortem_process_thread* thread) -> void {
  void* storage = thread->storage;
  auto* native = __builtin_launder(Data::cast<Process::Thread>(storage));
  native->~Thread();
}
