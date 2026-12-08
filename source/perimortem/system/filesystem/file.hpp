// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::System::Filesystem {

// Enables reading and writing entire files without needing to manage OS
// wrappers. I/O operations are performed syncronously. Paging and streaming
// aren't supported so the entire file must fit into memory which can make File
// operations increadibly expensive.
class File {
 public:
  // Reads the opened file into a new Global Bytes allocation.
  // Reads require a seekable stream and are limited to 64 GB. A shorter
  // transfer fails and later growth is not included.
  static EXPORTED(PERIMORTEM) auto read(View::Path path)
      -> Core::Storage::Option<Memory::Global::Bytes>;

  // Reads into the caller Arena and returns a View to the allocated bytes.
  // Stream sizing, transfer and closure follow the Global Bytes overload.
  static EXPORTED(PERIMORTEM) auto read(
      Memory::Allocator::Arena& arena,
      View::Path path) -> Core::Storage::Option<Core::View::Bytes>;

  // Creates or truncates the selected file and writes the complete source.
  // Success includes stream closure, including an empty write that truncates
  // the file. False reports a logged open, content or close failure.
  static EXPORTED(PERIMORTEM) auto write(
      Core::View::Bytes data,
      View::Path path) -> Bool;

  // Copies the complete source content before opening the destination for
  // replacement. A read failure leaves the destination untouched. A write
  // failure may leave partial destination content, as write documents. Copying
  // the same location is valid because source bytes are retained through the
  // write. Metadata is not copied. The read uses the stream and size
  // limits of File::read and retains its temporary allocation until return.
  static EXPORTED(PERIMORTEM) auto copy(
      View::Path source,
      View::Path destination) -> Bool;

  // Delegates removal to the host without preclassifying the selected
  // filesystem object. This preserves native link and directory behavior. The
  // host decides which object types are removable and False reports rejection
  // without logging.
  static EXPORTED(PERIMORTEM) auto remove(View::Path path) -> Bool;
};

}  // namespace Perimortem::System::Filesystem
