// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/result.hpp"
#include "perimortem/memory/container/resizable.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::System::Filesystem {
// Directory creates host directories and lists their immediate children in caller storage.
//
// Each operation queries the current location. An earlier observation cannot establish that the
// same directory still occupies it, so Directory retains neither a Path nor a host handle between
// operations.
class Directory {
 public:
  Directory() = delete;

  enum class Error : U8 { HostError, UnsupportedHost, InvalidName, OutputStorage, InvalidArgument };

  // Creates the directory selected by path. Parent directories must exist, and an existing entry is
  // left unchanged.
  static EXPORTED(PERIMORTEM) auto create(View::Path path) -> Bool;

  // Creates the directory or accepts an existing direct directory. An existing link, file or other
  // entry fails. Parent links retain host behavior.
  static EXPORTED(PERIMORTEM) auto open_or_create(View::Path path) -> Bool;

  // Removes one empty directory. The host handles links according to its directory removal rules.
  static EXPORTED(PERIMORTEM) auto remove(View::Path path) -> Bool;

  // Lists immediate children in host order. A directory with no observed children returns a null
  // Entry if the output accepts a zero size. On error, Directory requests a zero size to discard
  // any incomplete list. Keep the input Path separate and align output for Entry. Entries and their
  // Paths remain valid until output is resized, moved, reused or released.
  //
  // The scan follows links in the supplied Path and reports child links themselves. It sizes the
  // buffer before scanning again to write the list. Changes that exceed the measured capacity
  // return OutputStorage. A name outside Path's supported format returns InvalidName.
  static EXPORTED(PERIMORTEM) auto list(
      View::Path path,
      Memory::Container::Resizable<Core::Access::Bytes> output)
      -> Core::Storage::Result<Entry, Error>;
};

}  // namespace Perimortem::System::Filesystem
