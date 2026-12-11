// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/result.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::System::Filesystem {
// Entry records the kind and byte size reported for a filesystem path. Unknown
// means no entry type was established. Size reports the host's byte count
// wherever available and is zero otherwise. A directory's metadata size is
// not the sum of its contents.
//
// Directory supplies Entry with each child so filtering and size queries reuse
// metadata the host already returned. Public construction preserves that
// observation without another query. `inspect` obtains a host observation for a
// Path selected independently and reports any failure separately. Manually
// constructed entries are as reliable as the metadata used to create them.
//
// Inspection reports the final symbolic link itself. Windows reparse entries
// also report Link because they can redirect access. Parent components use
// the host's normal link behavior. Later filesystem changes can make the
// observation stale.
class Entry {
 public:
  enum class Kind : U8 { Unknown, File, Directory, Link, Other };

  // Missing means the host could not find the entry or resolve a parent as a
  // directory. HostError covers other host failures. UnsupportedHost has no native code.
  struct Failure {
    enum class Reason : U8 { Missing, HostError, UnsupportedHost };

    Reason reason;
    U32 native_code;
  };

  constexpr Entry(Kind kind = Kind::Unknown, Count size = 0) : kind(kind), size(size) {}

  // Reads metadata synchronously. On failure, native_code holds GetLastError on
  // Windows, errno on Linux, or zero when the host provides no inspection.
  static EXPORTED(PERIMORTEM) auto inspect(View::Path path)
      -> Core::Storage::Result<Entry, Failure>;

  constexpr auto get_kind() const -> Kind { return kind; }

  constexpr auto get_size() const -> Count { return size; }

 private:
  Kind kind;
  Count size;
};

}  // namespace Perimortem::System::Filesystem
