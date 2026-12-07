// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/global/bytes.hpp"

namespace Perimortem::System::Filesystem {

// Safely wraps filesystem paths by canonicalizing input forms as validated
// UTF-8 absolute host locations. Path guarantees a canonicalized location, but
// does not guarantee that it exists on disk or is reachable. Paths containing
// `.` or `..` are rejected to simplify the format.
// Both slash forms separate input components on every host. Encoding writes
// `/`, and colons within components are rejected to exclude stream syntax.
//
// Decoding uses one of these portable roots followed by a relative suffix:
//
// * `[root]:/` -> Drive Root
// * `[temp]:/` -> User's temp folder
// * `[home]:/` -> User's home directory
// * `[work]:/` -> Working directory
// * `[exec]:/` -> Executable's location
//
// Paths own the full native location. Encoding chooses the longest matching
// anchor and writes a portable spelling into caller supplied storage.
//
// Anchors are only captured once on first use. Each anchor is stored as UTF-8
// and uses 512 bytes including its terminator. Anchored paths larger than the
// available storage are marked as unavailable.
//
// Path's use `Global` memory storage so they can easily be used across threads.
// Windows keeps the extended drive spelling so appends and detaches do not
// change the native representation as a path grows or shrinks.
// Windows applications must use the UTF-8 process code page. Toolchain sets
// this in the executable manifest. Other consumers supply that configuration.
class Path {
 public:
  Path() = delete;
  Path(const Path&) = default;
  Path(Path&&) = default;
  auto operator=(const Path&) -> Path& = default;
  auto operator=(Path&&) -> Path& = default;
  ~Path() = default;

  // Resolves an anchored path into a native UTF-8 allocation.
  static EXPORTED(PERIMORTEM) auto decode(Core::View::Bytes source)
      -> Core::Storage::Option<Path>;

  // Writes the most specific portable anchor spelling into the supplied
  // storage. An unrepresentable path or insufficient space leaves it unchanged.
  // The returned View covers the written bytes without a terminator.
  // The destination must not overlap this Path's storage.
  EXPORTED(PERIMORTEM) auto encode(Core::Access::Bytes destination) const
      -> Core::Storage::Option<Core::View::Bytes>;

  // Returns the owned host spelling without allocating or converting it. The
  // underlying string is a null terminated UTF-8 string on every host. Callers
  // on Windows still need to perform any required UTF-16 conversions.
  EXPORTED(PERIMORTEM) auto get_native() const -> Core::View::NullTerminated;

  // Appends a relative path in place. Leading and trailing separators are
  // ignored.
  //
  // Returns False if the resulting path would be invalid and leaves the path
  // unchanged. Empty input succeeds without changing the path. The suffix may
  // refer to this Path.
  EXPORTED(PERIMORTEM) auto append(Core::View::Bytes relative) -> Bool;

  // Removes up to `layers` from the path, including files and directories.
  // `Count(-1)` moves directly to the filesystem root.
  // Detatching always stops at the filesystem root and calls at the root
  // leave it unchanged. The allocated buffer is retained for later appends.
  EXPORTED(PERIMORTEM) auto detach(Count layers) -> void;

  // Parent lookup is always valid as every decoded Path has an absolute
  // location. A filesystem root has no name and returns itself as its parent so
  // repeated calls are always guaranteed to be safe. Each call however creates
  // an independent path variable so `get_parent` always allocates.
  EXPORTED(PERIMORTEM) auto get_parent() const -> Path;

  // Returns the last segment in the path including it's extension if it has
  // one.
  EXPORTED(PERIMORTEM) auto get_name() const -> Core::View::Bytes;

  // Returns the suffix after the final interior period in the name. A period
  // at either boundary does not establish an extension.
  EXPORTED(PERIMORTEM) auto get_extension() const -> Core::View::Bytes;

  constexpr auto operator==(const Path& other) const -> Bool {
    return native == other.native;
  }

 private:
  Path(Memory::Global::Bytes&& native) : native(Core::Data::take(native)) {}

  Memory::Global::Bytes native;
};

}  // namespace Perimortem::System::Filesystem
