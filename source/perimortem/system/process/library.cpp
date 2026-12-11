// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/library.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <errhandlingapi.h>
#include <libloaderapi.h>
#include <sdkddkver.h>

#else

#include <dlfcn.h>

#endif

#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/textual.hpp"
#include "perimortem/memory/thread/bytes.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

#ifdef TOOLCHAIN_WINDOWS

static auto library_error(U32 code) -> Thread::Bytes {
  Storage::Bytes<96> buffer;
  Writer::Textual message(buffer);
  message << "Windows library operation failed. error="_view << code;
  return Thread::Bytes(message);
}

#else

// The loader retains its diagnostic until its next operation. Copy at most 4096 bytes into
// Thread::Bytes before that diagnostic changes.
constexpr Count max_loader_message_size = 4096;

#endif

auto Process::Library::open(Filesystem::View::Path path)
    -> Storage::Result<Library, Thread::Bytes> {
  const auto native = path.get_native().get_view();

#ifdef TOOLCHAIN_WINDOWS

  auto* handle = LoadLibraryExA(Data::cast<const char>(native.get_data()), nullptr, 0);
  if (!handle) {
    const U32 error = GetLastError();
    return library_error(error);
  }

#else

  auto* handle = dlopen(Data::cast<const char>(native.get_data()), RTLD_NOW | RTLD_LOCAL);
  if (!handle) {
    return Thread::Bytes(
        Perimortem::Core::View::NullTerminated(dlerror(), max_loader_message_size).get_view());
  }

#endif

  Library library;
  library.handle = handle;
  return library;
}

auto Process::Library::close() -> Bool {
  if (!handle) {
    return True;
  }

#ifdef TOOLCHAIN_WINDOWS

  const Bool released = FreeLibrary(Data::bit_cast<HMODULE>(handle)) != 0;

#else

  const Bool released = dlclose(handle) == 0;

#endif

  if (released) {
    handle = nullptr;
  }

  return released;
}

auto Process::Library::symbol(Perimortem::Core::View::Bytes name) const
    -> Storage::Result<void*, Thread::Bytes> {
  if (!handle) [[unlikely]] {
    return Thread::Bytes("Library has no module handle."_view);
  }

  Thread::Bytes terminated(name);
  terminated.append(0);

#ifdef TOOLCHAIN_WINDOWS

  // Windows declares all exported addresses as FARPROC even when the export is data. Convert that
  // loader result only at the untyped Library boundary.
  auto* address = Data::bit_cast<void*>(GetProcAddress(
      Data::bit_cast<HMODULE>(handle), Data::cast<const char>(terminated.get_view().get_data())));
  if (!address) {
    const U32 error = GetLastError();
    return library_error(error);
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
