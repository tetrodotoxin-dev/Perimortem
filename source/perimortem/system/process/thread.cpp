// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/thread.hpp"

#include "toolchain/compile/source_location.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <process.h>
#include <sdkddkver.h>
#include <windef.h>

// GetActiveProcessorCount observes all processor groups without allocating.
// GetLogicalProcessorInformationEx instead requires a variable sized buffer
// and topology traversal for this query. The direct count is in winbase.h.
#include <winbase.h>

#else

#include <pthread.h>
#include <sched.h>

#ifdef TOOLCHAIN_LINUX

#include <unistd.h>

#endif

#endif

#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/diagnostics/source.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/textual.hpp"
#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"

#ifndef TOOLCHAIN_WINDOWS

static_assert(
    sizeof(pthread_t) <= sizeof(U64) && alignof(pthread_t) <= alignof(U64),
    "pthread_t does not fit the thread token storage");

#endif

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Serialization;

#ifdef TOOLCHAIN_WINDOWS

static auto yield_thread() -> void {
  SwitchToThread();
}

#else

static auto yield_thread() -> void {
  sched_yield();
}

#endif

// Startup names originate in the spawning thread. Copying them into the new
// thread's Bibliotheca keeps diagnostic storage valid until native teardown
// releases that complete thread local archive.
static auto copy_thread_name(View::Bytes source) -> View::Bytes {
  if (source.is_empty()) {
    return View::Bytes();
  }

  const auto allocation = Allocator::Bibliotheca::check_out(source.get_size());
  Data::copy(allocation.get_data(), source.get_data(), source.get_size());
  return View::Bytes(allocation.get_data()[0], source.get_size());
}

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

static auto debugger_prefix(View::Bytes name, Count limit) -> View::Bytes {
  if (name.get_size() <= limit) {
    return name;
  }

  // A continuation byte at the cutoff belongs to the preceding UTF-8 character.
  while (limit > 0 && (name[limit] & 0xC0) == 0x80) {
    --limit;
  }

  return name.slice(0, limit);
}

#endif

static auto set_system_thread_name(View::Bytes name) -> void {
  if (name.is_empty()) {
    return;
  }

#ifdef TOOLCHAIN_WINDOWS

  Allocator::Arena arena;
  const auto encode = [&](const Encodings::Utf8& text) -> View::Vector<U16> {
    return text.to_utf16(arena);
  };

  const auto invalid = []() -> View::Vector<U16> { return {}; };

  const auto encoded = Encodings::Utf8::decode(debugger_prefix(name, 255)).visit(encode, invalid);
  if (!encoded.is_empty()) {
    SetThreadDescription(GetCurrentThread(), Data::bit_cast<PCWSTR>(encoded.get_data()));
  }

#elifdef TOOLCHAIN_LINUX

  Storage::Bytes<16> native_name(debugger_prefix(name, 15));
  pthread_setname_np(pthread_self(), Data::cast<char>(native_name.get_view().get_data()));

#endif
}

class ThreadInitializer {
 public:
  ThreadInitializer(
      View::Bytes requested_name,
      Process::Thread::Function& function,
      void* context,
      U64& handle)
      : requested_name(requested_name),
        function(function),
        context(context),
        sink(Diagnostics::Log::get_sink()),
        level(Diagnostics::Log::get_level()) {

#ifdef TOOLCHAIN_WINDOWS

    const auto start_thread = [](void* initializer) -> U32 {
      dispatch(initializer);
      return 0;
    };

    handle = _beginthreadex(nullptr, 0, start_thread, this, 0, nullptr);

    const bool failed = handle == 0;

#else

    pthread_t native_thread;
    const auto result = pthread_create(&native_thread, nullptr, dispatch, this);
    const bool failed = result != 0;
    if (!failed) {
      Data::copy(
          Data::cast<U8>(&handle), Data::cast<const U8>(&native_thread), sizeof(native_thread));
    }

#endif

    if (failed) {
      return;
    }

    // The acquire load pairs with `mark_initialized` after dispatch copies
    // every value held in this spawning frame. Construction cannot return
    // while the new thread still refers to the initializer.
    while (Bool(__atomic_load_n(&initialized.value, __ATOMIC_ACQUIRE)) != True) {
      yield_thread();
    }

    started = True;
  }

  ThreadInitializer(const ThreadInitializer&) = delete;
  auto operator=(const ThreadInitializer&) -> ThreadInitializer& = delete;

  auto has_started() const -> Bool { return started; }

 private:
  auto mark_initialized() -> void {
    __atomic_store_n(&initialized.value, True.value, __ATOMIC_RELEASE);
  }

  static auto dispatch(void* initializer_address) -> void* {
    auto& initializer = *Data::cast<ThreadInitializer>(initializer_address);

    View::Bytes name = copy_thread_name(initializer.requested_name);
    Diagnostics::Log::set_thread_name(name);
    set_system_thread_name(name);

    // Diagnostic routing begins with the spawning thread's policy. The
    // callback can replace any setting without mutating that source thread.
    Diagnostics::Log::set_sink(initializer.sink);
    Diagnostics::Log::set_level(initializer.level);

    Process::Thread::Function& function = initializer.function;
    void* context = initializer.context;

    {
      Diagnostics::Message<64> start_message(Diagnostics::Log::Level::Debug);
      start_message << "Process::Thread started."_view;
    }

    initializer.mark_initialized();
    function(context);

    // Completion uses the callback's current diagnostic policy because a
    // thread can deliberately replace the inherited sink while it runs.
    {
      Diagnostics::Message<64> completion_message(Diagnostics::Log::Level::Debug);
      completion_message << "Process::Thread completed."_view;
    }

    return nullptr;
  }

  View::Bytes requested_name;
  Process::Thread::Function& function;
  void* context;
  Diagnostics::Log::Sink sink;
  Diagnostics::Log::Level level;
  Bool initialized = False;
  Bool started = False;
};

Process::Thread::Thread(Thread&& source) : handle(source.handle), active(source.active) {
  source.handle = 0;
  source.active = False;
}

Process::Thread::~Thread() {
  join();
}

auto Process::Thread::operator=(Thread&& source) -> Thread& {
  if (this == &source) {
    return *this;
  }

  join();
  handle = source.handle;
  active = source.active;
  source.handle = 0;
  source.active = False;
  return *this;
}

auto Process::Thread::start(View::Bytes name, Function& function, void* context)
    -> Storage::Result<Thread, StartFailure> {
  Thread thread;
  ThreadInitializer initializer(name, function, context, thread.handle);
  if (!initializer.has_started()) {
    return StartFailure::HostRejected;
  }

  thread.active = True;
  return Data::take(thread);
}

#ifdef TOOLCHAIN_WINDOWS

[[gnu::cold, clang::noinline]] static auto log_close_failure(
    Toolchain::Compile::SourceLocation location = Toolchain::Compile::SourceLocation::current())
    -> void {
  const U32 close_error = GetLastError();
  Diagnostics::Message<256> failure(Diagnostics::Log::Level::Error, Diagnostics::Source(location));
  failure << "Process::Thread finished its callback but could not release "
             "the native handle. Execution can continue, but the handle may "
             "remain until process exit. error="_view
          << close_error;
}

#endif

// A failed wait can leave the callback running. Terminate before the caller
// can reclaim its context. Keep the diagnostic buffer off the join stack.
[[noreturn, gnu::cold, clang::noinline]] static auto fail_join(
    S64 error,
    Toolchain::Compile::SourceLocation location = Toolchain::Compile::SourceLocation::current())
    -> void {
  Storage::Bytes<320> diagnostic;
  Writer::Textual message(diagnostic);
  message << "Process::Thread cannot guarantee its callback stopped after the "
             "native join failed. Terminating before caller context can become "
             "inaccessible. Check for native handle corruption or concurrent "
             "join calls. error="_view
          << error;
  Diagnostics::Log::fatal(
      diagnostic.slice(0, message.get_location()), Diagnostics::Source(location));
}

auto Process::Thread::join() -> void {
  if (!active) {
    return;
  }

#ifdef TOOLCHAIN_WINDOWS

  // `_beginthreadex` returns a thread HANDLE through `uintptr_t`. Thread
  // retains that exact representation until join supplies it to
  // WaitForSingleObject and CloseHandle. No other operation interprets it.
  HANDLE native_thread = Data::bit_cast<HANDLE>(handle);
  const auto waited = WaitForSingleObject(native_thread, INFINITE);
  if (waited != WAIT_OBJECT_0) [[unlikely]] {
    const U32 error = waited == WAIT_FAILED ? GetLastError() : waited;
    fail_join(error);
  }

  const Bool closed = CloseHandle(native_thread);
  if (!closed) [[unlikely]] {
    log_close_failure();
  }

#else

  pthread_t native_thread;
  Data::copy(Data::cast<U8>(&native_thread), Data::cast<const U8>(&handle), sizeof(native_thread));

  const S32 error = pthread_join(native_thread, nullptr);
  if (error != 0) [[unlikely]] {
    fail_join(error);
  }

#endif

  handle = 0;
  active = False;
}

auto Process::Thread::capacity() -> Count {

#ifdef TOOLCHAIN_WINDOWS

  const auto count = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
  return count > 0 ? Count(count) : Count(1);

#elifdef TOOLCHAIN_LINUX

  const auto count = sysconf(_SC_NPROCESSORS_ONLN);
  return count > 0 ? Count(count) : Count(1);

#else

  return 1;

#endif
}
