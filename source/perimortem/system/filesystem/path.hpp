// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/storage/pair.hpp"
#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/system/filesystem/path.h"
#include "perimortem/system/filesystem/view/path.hpp"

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
// Paths own the full native location. Their Views expose inspection and encode
// the longest matching anchor into caller supplied storage.
//
// Anchors are only captured once on first use. Each anchor is stored as UTF-8
// and uses 512 bytes including its terminator. Anchored paths larger than the
// available storage are marked as unavailable.
//
// The supplied Bytes type owns the native storage and selects its allocation
// and lifetime rules. Global storage is the default. Managed storage requires
// an Arena when decoding. Copies use that Arena unless another is supplied.
// Windows keeps the extended drive spelling so appends and detaches do not
// change the native representation as a path grows or shrinks.
// Windows applications must use the UTF-8 process code page. Toolchain sets
// this in the executable manifest. Other consumers supply that configuration.
template <typename bytes_type = Memory::Global::Bytes>
class Path {
 public:

#ifdef TOOLCHAIN_WINDOWS

  static constexpr U8 native_separator = '\\';

#else

  static constexpr U8 native_separator = '/';

#endif

  // Each table index selects the same captured anchor for every Bytes type.
  static constexpr Core::Storage::Pair<Core::View::Bytes, U8>
      anchor_prefixes[] = {
        {"[root]:"_view, 0}, {"[temp]:"_view, 1}, {"[home]:"_view, 2},
        {"[work]:"_view, 3}, {"[exec]:"_view, 4},
  };

  // Longer matches win. Equal matches prefer temp, home, work, then exec,
  // with root last so a more useful name wins when anchors coincide.
  static constexpr U8 encoding_order[] = {1, 2, 3, 4, 0};

  Path() = delete;
  Path(const Path&) = default;
  Path(Path&&) = default;
  auto operator=(const Path&) -> Path& = default;
  auto operator=(Path&&) -> Path& = default;
  ~Path() = default;

  // Copies a validated Path into the selected storage. Configuration arguments
  // select the destination Bytes allocator, such as an Arena for Managed Bytes.
  // Explicit construction prevents implicit copies across storage types.
  template <typename other_bytes_type, typename... configuration_type>
  explicit Path(
      const Path<other_bytes_type>& source,
      configuration_type&... configuration)
    requires(__is_constructible(bytes_type, configuration_type&...))
      : Path(source.get_view(), configuration...) {}

  // Copies the complete native location and its terminator into selected Bytes
  // storage. Explicit construction prevents implicit allocation when a View is
  // passed where an owning Path is expected.
  template <typename... allocation_type>
  explicit Path(View::Path source, allocation_type&... allocation)
    requires(__is_constructible(bytes_type, allocation_type&...))
      : native(allocation...) {
    const auto source_bytes = source.get_abi().native;
    native.ensure_capacity(source_bytes.size + 1);
    native.concat(Core::View::Bytes(source_bytes));
    native.append(0);
  }

  // Arena containers use this constructor to materialize a Path in their own
  // Arena before the source Arena can be reset.
  template <typename configuration_type>
    requires(
        __is_constructible(bytes_type, configuration_type&, const bytes_type&))
  Path(configuration_type& configuration, const Path& source)
      : native(configuration, source.native) {}

  // Resolves an anchored path using the supplied Bytes configuration. Invalid
  // input is rejected before allocating storage for the native location.
  template <typename... configuration_type>
    requires(__is_constructible(bytes_type, configuration_type&...))
  static auto decode(
      Core::View::Bytes source,
      configuration_type&... configuration) -> Core::Storage::Option<Path> {
    const auto parts = perimortem_filesystem_path_prepare(source);
    if (!parts.root.data) {
      return {};
    }

    // Preparation keeps ranges into the input and captured anchor, so the
    // chosen allocator only reserves storage after validation has succeeded.
    bytes_type native(configuration...);
    native.forgetful_resize(parts.root.size + parts.suffix.size + 2);

    const auto path =
        perimortem_filesystem_path_write(parts, native.get_access());
    native.resize(path.native.size + 1);
    return Path(Core::Data::take(native));
  }

  // Returns the validated location as a filesystem View. The container retains
  // its storage, so the conversion does not copy or allocate bytes.
  auto get_view() const -> View::Path {
    return View::Path({native.get_view().slice(0, native.get_size() - 1)});
  }

  operator View::Path() const { return get_view(); }

  // Identifies the source Arena during Managed container materialization so
  // copying into another Arena also copies the Path's byte storage.
  auto get_arena() const -> decltype(auto)
    requires requires(const bytes_type& bytes) { bytes.get_arena(); }
  {
    return native.get_arena();
  }

  // Appends a relative path in place. Leading and trailing separators are
  // ignored.
  //
  // Returns False if the resulting path would be invalid and leaves the path
  // unchanged. Empty input succeeds without changing the path. The suffix may
  // refer to this Path.
  auto append(Core::View::Bytes relative) -> Bool {
    auto parts = perimortem_filesystem_path_prepare_append(
        get_view().get_abi(), relative);
    if (!parts.root.data) {
      return False;
    }

    if (parts.suffix.size == 0) {
      return True;
    }

    const Count root_size = parts.root.size;
    const U8 last = native.get_view()[root_size - 1];
    const Bool separator = last != '/' && last != '\\';
    native.resize(root_size);
    if (separator) {
      native.append('/');
    }

    const Count start = native.get_size();
    native.concat(Core::View::Bytes(parts.suffix));
    native.append(0);

    // `concat` preserves aliased suffixes across growth. Reacquire both ranges
    // afterward so the shared writer sees the container's current allocation.
    parts.root = native.get_view().slice(0, root_size);
    parts.suffix =
        native.get_view().slice(start, native.get_size() - start - 1);
    perimortem_filesystem_path_write(parts, native.get_access());
    return True;
  }

  // Removes up to `layers` from the path, including files and directories.
  // `Count(-1)` moves directly to the filesystem root.
  // Detatching always stops at the filesystem root and calls at the root
  // leave it unchanged. The allocated buffer is retained for later appends.
  auto detach(Count layers) -> void {
    const auto path =
        perimortem_filesystem_path_detach(native.get_access(), layers);
    native.resize(path.native.size + 1);
  }

  template <typename other_bytes_type>
  auto operator==(const Path<other_bytes_type>& other) const -> Bool {
    return get_view() == other.get_view();
  }

 private:
  Path(bytes_type&& native) : native(Core::Data::take(native)) {}

  bytes_type native;
};

}  // namespace Perimortem::System::Filesystem
