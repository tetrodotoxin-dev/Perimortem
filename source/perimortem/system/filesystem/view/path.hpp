// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"

namespace Perimortem::System::Filesystem::View {
// Path shares a validated native location with filesystem I/O. The native byte range includes the
// trailing zero so File, Entry and Library can pass its address to the host without copying.
class Path {
 public:
  // Returns the filesystem root prefix of a native UTF-8 location.
  static EXPORTED(PERIMORTEM) auto get_root(Core::View::Bytes source) -> Core::View::Bytes;

  // Returns the captured native anchor at an index from Path's prefix table. The index must be one
  // of that table's values. Unavailable anchors are empty. All Path storage types share this
  // capture, initialized once on first use.
  static EXPORTED(PERIMORTEM) auto get_anchor(U8 index) -> Core::View::Bytes;

  EXPORTED(PERIMORTEM) auto get_view() const -> Core::View::Bytes { return native; }

  // Returns the byte storage as a C string for host calls.
  EXPORTED(PERIMORTEM) auto get_native() const -> const char* {
    return Core::Data::cast<const char>(native.get_data());
  }

  // Returns the exact number of bytes encode writes, excluding a terminator.
  EXPORTED(PERIMORTEM) auto calculate_encode_size() const -> Count;

  // Writes the most specific matching anchor into separate storage, using `[root]:/` as the
  // fallback. The result excludes a terminator. If the destination is too small, its bytes are left
  // intact.
  EXPORTED(PERIMORTEM) auto encode(Core::Access::Bytes destination) const
      -> Core::Storage::Option<Core::View::Bytes>;

  // Returns the last segment of the native path, including any extension.
  EXPORTED(PERIMORTEM) auto get_name() const -> Core::View::Bytes;

  // Returns the suffix after the last period inside the name. Periods at either boundary do not
  // establish an extension.
  EXPORTED(PERIMORTEM) auto get_extension() const -> Core::View::Bytes;

  EXPORTED(PERIMORTEM) auto operator==(const Path& other) const -> Bool {
    return native == other.native;
  }

 protected:
  // Path and the C ABI adapters supply a validated native range including its trailing zero.
  explicit constexpr Path(Core::View::Bytes native) : native(native) {}

 private:
  Core::View::Bytes native;
};

}  // namespace Perimortem::System::Filesystem::View

static_assert(__is_standard_layout(Perimortem::System::Filesystem::View::Path));
static_assert(__is_trivially_copyable(Perimortem::System::Filesystem::View::Path));
