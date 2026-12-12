// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/result.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::System::Filesystem {
// Entry pairs a Path View with the kind observed by the host.
//
// Directory can link observations in scan order. Copying an Entry shares its Path and successor.
// Default construction produces a null Entry. A standalone inspection has a Path and no successor.
// Public construction lets Directory reuse metadata from its scan.
//
// Inspection reports the final symbolic link itself. Windows reparse entries also report Link
// because they can redirect access. Parent components use the host's normal link behavior. Later
// filesystem changes can make the observation stale.
class Entry {
 public:
  enum class Kind : U8 { Unknown, File, Directory, Link, Other };

  // Missing means the host could not find the entry or resolve a parent as a directory. HostError
  // covers other host failures. UnsupportedHost has no native code.
  struct Failure {
    enum class Reason : U8 { Missing, HostError, UnsupportedHost };

    Reason reason;
    U32 native_code;
  };

  constexpr Entry() = default;

  constexpr Entry(View::Path path, Kind kind, const Entry* next = nullptr)
      : native(path.get_view()), next(next), kind(kind) {}

  // Reads metadata synchronously and shares the supplied Path. On failure, native_code holds
  // GetLastError on Windows, errno on Linux, or zero when the host provides no inspection.
  static EXPORTED(PERIMORTEM) auto inspect(View::Path path)
      -> Core::Storage::Result<Entry, Failure>;

  // Renames the current entry at source within its filesystem. The destination must be vacant. When
  // source selects a final symbolic link, the link itself moves.
  static EXPORTED(PERIMORTEM) auto rename(View::Path source, View::Path destination) -> Bool;

  constexpr auto is_null() const -> Bool { return native.is_empty(); }

  // The entry must contain an observation before its bytes can be used as a Path.
  auto get_path() const -> View::Path { return Native(native); }

  constexpr auto get_kind() const -> Kind { return kind; }

  // Copies the successor. Traversal stays at a null Entry after reaching the end of the list.
  constexpr auto get_next() const -> Entry { return next ? *next : Entry(); }

 private:
  class Native final : public View::Path {
   public:
    Native(Core::View::Bytes location) : View::Path(location) {}
  };

  Core::View::Bytes native;
  const Entry* next = nullptr;
  Kind kind = Kind::Unknown;
};

}  // namespace Perimortem::System::Filesystem
