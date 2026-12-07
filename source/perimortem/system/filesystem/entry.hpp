// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/system/filesystem/path.hpp"

namespace Perimortem::System::Filesystem {

// Entry records the kind and byte size reported for a filesystem path. Unknown
// means no entry type was established. Size reports the host's byte count
// wherever available and is zero otherwise. A directory's metadata size is
// not the sum of its contents.
//
// `inspect` creates an authoritative host observation. Public construction
// allows APIs such as Directory to reuse metadata without another host query.
// Manually constructed entries are fallible unless their producer is an
// authoritative API.
//
// Inspection reports the final symbolic link itself. Windows reparse entries
// also report Link because they can redirect access. Parent components use
// the host's normal link behavior. Later filesystem changes can make the
// observation stale.
class Entry {
 public:
  enum class Kind : U8 { Unknown, File, Directory, Link, Other };

  constexpr Entry(Kind kind = Kind::Unknown, Count size = 0)
      : kind(kind), size(size) {}

  static EXPORTED(PERIMORTEM) auto inspect(const Path& path) -> Entry;

  constexpr auto get_kind() const -> Kind { return kind; }
  constexpr auto get_size() const -> Count { return size; }

 private:
  Kind kind;
  Count size;
};

}  // namespace Perimortem::System::Filesystem
