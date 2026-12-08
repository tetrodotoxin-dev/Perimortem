// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/system/filesystem/view/path.h"

namespace Perimortem::System::Filesystem::View {

// Path shares a validated native location with filesystem I/O. File, Entry and
// Library accept this View so the owner can use any Bytes allocator without
// copying its storage. Mutating or releasing the owner invalidates the View.
class Path {
 public:
  // Returns the filesystem root prefix of a native UTF-8 location.
  static EXPORTED(PERIMORTEM) auto get_root(Core::View::Bytes source)
      -> Core::View::Bytes;

  // Returns the captured native anchor at an index from Path's prefix table.
  // The index must be one of that table's values. Unavailable anchors are
  // empty. All Path storage types share this capture, initialized once on first
  // use.
  static EXPORTED(PERIMORTEM) auto get_anchor(U8 index) -> Core::View::Bytes;

  // Explicit construction marks an unchecked ABI conversion. The caller
  // supplies a nonempty record satisfying the C Path representation contract.
  explicit Path(perimortem_filesystem_view_path value) : value(value) {}

  auto get_abi() const -> perimortem_filesystem_view_path { return value; }
  auto get_native() const -> Core::View::NullTerminated {
    return Core::View::NullTerminated(
        Core::Data::cast<const char>(value.native.data), value.native.size + 1);
  }

  // Writes the most specific anchor spelling into nonoverlapping storage.
  // The returned range excludes a terminator. Failure leaves storage unchanged.
  // Paths retain their location rather than the original anchor name, so
  // encoding can choose another anchor for the same location. No match means
  // this location has no portable spelling among the captured anchors.
  auto encode(Core::Access::Bytes destination) const
      -> Core::Storage::Option<Core::View::Bytes> {
    const auto result =
        perimortem_filesystem_view_path_encode(value, destination);
    if (!result.data) {
      return {};
    }

    return Core::View::Bytes(result);
  }

  // Returns the last segment in the path including its extension if it has one.
  auto get_name() const -> Core::View::Bytes {
    return Core::View::Bytes(perimortem_filesystem_view_path_get_name(value));
  }

  // Returns the suffix after the last period inside the name. Periods at
  // either boundary do not establish an extension.
  auto get_extension() const -> Core::View::Bytes {
    return Core::View::Bytes(
        perimortem_filesystem_view_path_get_extension(value));
  }

  auto operator==(const Path& other) const -> Bool {
    return Core::View::Bytes(value.native) ==
           Core::View::Bytes(other.value.native);
  }

 private:
  perimortem_filesystem_view_path value;
};

}  // namespace Perimortem::System::Filesystem::View

// The View stores the C record directly. Size, alignment and trivial copying
// checks keep C++ convenience methods from changing that representation.
static_assert(
    sizeof(Perimortem::System::Filesystem::View::Path) ==
    sizeof(perimortem_filesystem_view_path));
static_assert(
    alignof(Perimortem::System::Filesystem::View::Path) ==
    alignof(perimortem_filesystem_view_path));
static_assert(__is_standard_layout(Perimortem::System::Filesystem::View::Path));
static_assert(
    __is_trivially_copyable(Perimortem::System::Filesystem::View::Path));
