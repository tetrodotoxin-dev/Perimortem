// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/library.hpp"

#include "toolchain/compile/source_location.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <errhandlingapi.h>
#include <libloaderapi.h>
#include <sdkddkver.h>

#else

#include <dlfcn.h>

#endif

#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/diagnostics/source.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/textual.hpp"
#include "perimortem/memory/thread/bytes.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

#ifdef TOOLCHAIN_WINDOWS

static auto library_error() -> Thread::Bytes {
  const auto code = GetLastError();
  Storage::Bytes<96> buffer;
  Writer::Textual message(buffer);
  message << "Windows library operation failed. error="_view << U32(code);
  return Thread::Bytes(message);
}

#else

// The loader retains its diagnostic until its next operation. Copy at most
// 4096 bytes into Thread::Bytes before that diagnostic changes.
constexpr Count max_loader_message_size = 4096;

#endif

// Give the unload diagnostic its own stack frame so only a failed release
// reserves space for the message buffer.
[[gnu::cold, clang::noinline]] static auto log_unload_failure(
    Toolchain::Compile::SourceLocation location = Toolchain::Compile::SourceLocation::current())
    -> void {

#ifdef TOOLCHAIN_WINDOWS

  const U32 error = GetLastError();
  constexpr Count message_capacity = 256;

#else

  const auto* error = dlerror();
  constexpr Count message_capacity = max_loader_message_size + 192;

#endif

  const auto describe = [&](Diagnostics::Message& message) {
    message << "Process::Library could not release its native module handle. "
               "The module may remain loaded until process exit. error="_view;

#ifdef TOOLCHAIN_WINDOWS

    message << error;

#else

    message << Perimortem::Core::View::NullTerminated(error, max_loader_message_size).get_view();

#endif
  };

  Diagnostics::Message::write<message_capacity>(
      Diagnostics::Log::Level::Error, describe, Diagnostics::Source(location));
}

Process::Library::Library(Library&& source) : handle(source.handle) {
  source.handle = nullptr;
}

Process::Library::~Library() {
  if (!handle) {
    return;
  }

#ifdef TOOLCHAIN_WINDOWS

  // `open` stores LoadLibraryExA's HMODULE in Library's `void*` field. Recreate
  // the Windows handle type only while returning that same value to
  // FreeLibrary.
  const Bool released = FreeLibrary(Data::bit_cast<HMODULE>(handle));

#else

  const Bool released = dlclose(handle) == 0;

#endif

  if (!released) [[unlikely]] {
    log_unload_failure();
  }
}

auto Process::Library::open(Filesystem::View::Path path)
    -> Storage::Result<Library, Thread::Bytes> {
  const auto native = path.get_native().get_view();

#ifdef TOOLCHAIN_WINDOWS

  auto* handle = LoadLibraryExA(Data::cast<const char>(native.get_data()), nullptr, 0);
  if (!handle) {
    return library_error();
  }

#else

  auto* handle = dlopen(Data::cast<const char>(native.get_data()), RTLD_NOW | RTLD_LOCAL);
  if (!handle) {
    return Thread::Bytes(
        Perimortem::Core::View::NullTerminated(dlerror(), max_loader_message_size).get_view());
  }

#endif

  return Library(handle);
}

auto Process::Library::symbol(Perimortem::Core::View::Bytes name) const
    -> Storage::Result<void*, Thread::Bytes> {
  if (!handle) [[unlikely]] {
    return Thread::Bytes("Library has no module handle."_view);
  }

  Thread::Bytes terminated(name);
  terminated.append(0);

#ifdef TOOLCHAIN_WINDOWS

  // Windows declares all exported addresses as FARPROC even when the export is
  // data. Convert that loader result only at the untyped Library boundary.
  auto* address = Data::bit_cast<void*>(GetProcAddress(
      Data::bit_cast<HMODULE>(handle), Data::cast<const char>(terminated.get_view().get_data())));
  if (!address) {
    return library_error();
  }

#else

  dlerror();

  auto* address = dlsym(handle, Data::cast<const char>(terminated.get_view().get_data()));
  const auto* error = dlerror();
  if (error) {
    return Thread::Bytes(
        Perimortem::Core::View::NullTerminated(error, max_loader_message_size).get_view());
  }

#endif

  return address;
}
