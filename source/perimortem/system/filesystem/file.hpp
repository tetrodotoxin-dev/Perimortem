// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/container/resizable.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::System::Filesystem {
// Enables reading and writing entire files without needing to manage OS wrappers. I/O operations
// are performed syncronously. Paging and streaming aren't supported so the entire file must fit
// into memory which can make File operations increadibly expensive.
class File {
 public:
  // Reads a seekable file into caller storage and returns a View valid until that storage changes.
  // Keep the Path separate from output. The measured size must fit in the largest Bibliotheca block
  // after allowing for an Arena page link, so the same limit works with Managed storage.
  //
  // Opening, sizing and storage refusal leave output intact. The read fills the measured extent
  // even if the file grows. If transfer or closure fails after resizing, File requests a zero size
  // so the caller can discard the incomplete output.
  static EXPORTED(PERIMORTEM) auto read(
      View::Path path,
      Memory::Container::Resizable<Core::Access::Bytes> output)
      -> Core::Storage::Option<Core::View::Bytes>;

  // Creates or truncates the selected file and writes the complete source. Success includes stream
  // closure, including an empty write that truncates the file. False reports a logged open, content
  // or close failure.
  static EXPORTED(PERIMORTEM) auto write(Core::View::Bytes data, View::Path path) -> Bool;

  // Appends bytes to the file and creates it if missing. An empty append leaves existing contents
  // intact. A failed transfer or close can leave some of the new bytes written.
  static EXPORTED(PERIMORTEM) auto append(Core::View::Bytes data, View::Path path) -> Bool;

  // Copies the complete source content before opening the destination for replacement. A read
  // failure leaves the destination untouched. A write failure may leave partial destination
  // content, as write documents. Copying the same location is valid because source bytes are
  // retained through the write. Metadata is not copied.
  static EXPORTED(PERIMORTEM) auto copy(View::Path source, View::Path destination) -> Bool;

  // Delegates removal to the host without preclassifying the selected filesystem object. This
  // preserves native link and directory behavior. The host decides which object types are removable
  // and False reports rejection without logging.
  static EXPORTED(PERIMORTEM) auto remove(View::Path path) -> Bool;
};

}  // namespace Perimortem::System::Filesystem
