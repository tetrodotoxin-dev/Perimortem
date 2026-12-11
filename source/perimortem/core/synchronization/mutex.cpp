// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/synchronization/mutex.hpp"

#include <stdio.h>
#include <stdlib.h>

#ifdef TOOLCHAIN_WINDOWS

#include <sdkddkver.h>
#include <synchapi.h>

#else

#include <pthread.h>

#endif

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Memory;

// Diagnostics::Log uses Mutex to serialize shared sinks. A native mutex failure cannot reenter Log
// without depending on the failed synchronization path, so the primitive reports directly to stderr
// before terminating the process.
[[noreturn]] static auto native_failure(const char* message) -> void {
  fputs(message, stderr);
  fputc('\n', stderr);
  fflush(stderr);
  abort();
}

// NativeMutex owns the host primitive behind Mutex's fixed storage. Its complete lifetime stays
// here so the SDK needs no host declarations.
class NativeMutex {
 public:
  NativeMutex() {

#ifdef TOOLCHAIN_WINDOWS

    InitializeSRWLock(&native);

#else

    if (pthread_mutex_init(&native, nullptr) != 0) {
      native_failure("Core::Synchronization::Mutex could not initialize its native mutex.");
    }

#endif
  }

  ~NativeMutex() {

#ifndef TOOLCHAIN_WINDOWS

    if (pthread_mutex_destroy(&native) != 0) {
      native_failure("Core::Synchronization::Mutex was destroyed while still in use.");
    }

#endif
  }

  auto lock() -> void {

#ifdef TOOLCHAIN_WINDOWS

    AcquireSRWLockExclusive(&native);

#else

    if (pthread_mutex_lock(&native) != 0) {
      native_failure("Core::Synchronization::Mutex could not acquire its native mutex.");
    }

#endif
  }

  auto unlock() -> void {

#ifdef TOOLCHAIN_WINDOWS

    ReleaseSRWLockExclusive(&native);

#else

    if (pthread_mutex_unlock(&native) != 0) {
      native_failure("Core::Synchronization::Mutex could not release its native mutex.");
    }

#endif
  }

 private:
#ifdef TOOLCHAIN_WINDOWS

  SRWLOCK native;

#else

  pthread_mutex_t native;

#endif
};

static_assert(sizeof(NativeMutex) <= 64, "native mutex exceeds opaque storage");
static_assert(alignof(NativeMutex) <= 16, "native mutex exceeds opaque alignment");

static auto get_native(U8* implementation) -> NativeMutex& {
  return *Data::cast<NativeMutex>(implementation);
}

Synchronization::Mutex::Lock::Lock(Mutex& mutex) : mutex(mutex) {
  mutex.lock();
}

Synchronization::Mutex::Lock::~Lock() {
  mutex.unlock();
}

Synchronization::Mutex::Mutex() {
  Lifetime::construct<NativeMutex>(implementation);
}

Synchronization::Mutex::~Mutex() {
  get_native(implementation).~NativeMutex();
}

auto Synchronization::Mutex::lock() -> void {
  get_native(implementation).lock();
}

auto Synchronization::Mutex::unlock() -> void {
  get_native(implementation).unlock();
}
