// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/result.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::System::Process {
// Library retains one native loader handle in the current process. Each
// successful open returns a distinct handle, and destruction asks the host to
// release it. A rejected release logs an error and leaves final module cleanup
// to the process rather than aborting otherwise valid execution.
//
// A symbol address remains valid while a Library keeps its module loaded. A
// move transfers that ownership to the destination. The caller converts the
// address to the function or data type declared by the loaded interface.
// Failure text owns its bytes in the calling thread. The Result releases that
// storage when it is replaced or destroyed.
class Library {
 public:
  // Loads this Path's host location and retains the module independently of
  // the Path afterward. Missing or unloadable modules return owned error text.
  static EXPORTED(PERIMORTEM) auto open(Filesystem::View::Path path)
      -> Core::Storage::Result<Library, Memory::Thread::Bytes>;

  EXPORTED(PERIMORTEM) Library(Library&& source);
  Library(const Library&) = delete;
  auto operator=(const Library&) -> Library& = delete;
  EXPORTED(PERIMORTEM) ~Library();

  // Looks up a symbol in the loaded module. A missing symbol or a Library
  // whose handle has moved returns owned error text.
  EXPORTED(PERIMORTEM) auto symbol(Core::View::Bytes name) const
      -> Core::Storage::Result<void*, Memory::Thread::Bytes>;

 private:
  // Only a successful `open()` can construct Library from a native handle.
  // Explicit private construction prevents conversion from an arbitrary
  // pointer and keeps loader failure in the returned Result.
  explicit Library(void* handle) : handle(handle) {}

  void* handle;
};

}  // namespace Perimortem::System::Process
