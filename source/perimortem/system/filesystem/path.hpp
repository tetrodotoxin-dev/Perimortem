// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/global/bytes.hpp"

namespace Perimortem::System::Filesystem {

// Safely wraps filesystem paths by canonicalizing input forms as validated
// UTF-8 absolute host locations. Path guarantees a canonicalized location, but
// does not guarantee that it exists on disk or is reachable. Paths containing
// `.` or `..` are rejected to simplify the format.
//
// Absolute paths are supported, but to support better canonicalization the
// following prefixes that can be used to anchor paths to commonly used
// locations in a host agnostic way:
//
// * `[root]:/` -> Drive Root
// * `[temp]:/` -> User's temp folder
// * `[home]:/` -> User's home directory
// * `[work]:/` -> Working directory
// * `[exec]:/` -> Executable's location
//
// Anchors are only used during path decoding. Successfully decoded paths use
// the actual full native location so there is no runtime memory savings from
// using anchors.
//
// Anchors are only captured once on first use. Each anchor is stored as UTF-8
// and uses 512 bytes including its terminator. Anchored paths larger than the
// available storage are marked as unavailable.
//
// Path's use `Global` memory storage so they can easily be used across threads.
// On Window's machines Path automatically converts long paths into UNC paths.
class Path {
 public:
  Path() = delete;
  Path(const Path&) = default;
  Path(Path&&) = default;
  auto operator=(const Path&) -> Path& = default;
  auto operator=(Path&&) -> Path& = default;
  ~Path() = default;

  // Copies a validated absolute UTF-8 location, expanding an anchor when
  // present.
  static EXPORTED(PERIMORTEM) auto decode(Core::View::Bytes source)
      -> Core::Storage::Option<Path>;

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
