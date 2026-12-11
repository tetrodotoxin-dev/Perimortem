// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/result.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::System::Process {
// Library gives the caller explicit control over how long a module stays loaded.
// Each successful open acquires one loader reference that the caller must close.
//
// Copies share the same reference. Closing it ends access through every copy.
// Keep a reference open while any code can still use its symbol addresses.
class Library {
 public:
  // Loads this Path's host location and retains the module independently of
  // the Path afterward. Missing or unloadable modules return owned error text.
  static EXPORTED(PERIMORTEM) auto open(Filesystem::View::Path path)
      -> Core::Storage::Result<Library, Memory::Thread::Bytes>;

  // Releases this reference and clears the handle on success. A cleared handle
  // returns True on subsequent calls. False leaves the handle unchanged.
  // The loader can keep the module resident after a successful release.
  EXPORTED(PERIMORTEM) auto close() -> Bool;

  // Looks up a symbol in the loaded module. The caller converts the address
  // to the type declared by the loaded interface. Missing symbols and closed
  // handles return owned error text.
  EXPORTED(PERIMORTEM) auto symbol(Core::View::Bytes name) const
      -> Core::Storage::Result<void*, Memory::Thread::Bytes>;

 private:
  Library() = default;

  void* handle;
};

static_assert(__is_trivial(Library));
static_assert(__is_standard_layout(Library));
static_assert(sizeof(Library) == sizeof(void*));

}  // namespace Perimortem::System::Process
