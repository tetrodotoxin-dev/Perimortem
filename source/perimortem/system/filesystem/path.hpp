// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/storage/pair.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::System::Filesystem {
// Safely wraps filesystem paths by canonicalizing input forms as validated UTF-8 absolute host
// locations. Path guarantees a canonicalized location, but does not guarantee that it exists on
// disk or is reachable. Paths containing `.` or `..` are rejected to simplify the format. Both
// slash forms separate input components on every host. Encoding writes `/`, and colons within
// components are rejected to exclude stream syntax.
//
// Decoding uses one of these portable roots followed by a relative suffix:
//
// * `[root]:/` -> Filesystem root, on the application's drive on Windows
// * `[temp]:/` -> User's temp folder
// * `[home]:/` -> User's home directory
// * `[work]:/` -> Working directory
// * `[exec]:/` -> Executable's location
//
// Paths own the full native location and its terminator. Their Views let host calls use the
// location directly. Encoding selects the longest matching anchor. The `[root]:/` fallback
// preserves the location relative to its root. On Windows it resolves on the application's drive
// the next time it is decoded.
//
// Moving a Path can leave the source without a location. Assign it a valid Path before using the
// source for filesystem operations, comparison or conversion to a View.
//
// Anchors are captured once, on first use. Each captured root has room for 512 UTF-8 bytes
// including its terminator. A root that does not fit is unavailable. Decoding a suffix uses the
// selected allocator's storage.
//
// The supplied Bytes type owns the native storage and selects its allocation and lifetime rules.
// Global storage is the default. Managed storage requires an Arena when decoding. Copies use that
// Arena unless another is supplied. Windows keeps the extended drive spelling so appends and
// detaches do not change the native representation as a path grows or shrinks. Windows applications
// must use the UTF-8 process code page. Toolchain sets this in the executable manifest. Other
// consumers supply that configuration.
template <typename bytes_type = Memory::Global::Bytes>
class Path {
 public:
  // Each table index selects the same captured anchor for every Bytes type.
  static constexpr Core::Storage::Pair<Core::View::Bytes, U8> anchor_prefixes[] = {
    {"[root]:"_view, 0}, {"[temp]:"_view, 1}, {"[home]:"_view, 2},
    {"[work]:"_view, 3}, {"[exec]:"_view, 4},
  };

  // Longer matches win. Equal matches prefer temp, home, work, then exec, with root last so a more
  // useful name wins when anchors coincide.
  static constexpr U8 encoding_order[] = {1, 2, 3, 4, 0};

  Path() = delete;
  Path(const Path&) = default;
  Path(Path&&) = default;
  auto operator=(const Path&) -> Path& = default;
  auto operator=(Path&&) -> Path& = default;
  ~Path() = default;

  // Copies a validated Path into the selected storage. Configuration arguments select the
  // destination Bytes allocator, such as an Arena for Managed Bytes. Explicit construction prevents
  // implicit copies across storage types.
  template <typename other_bytes_type, typename... configuration_type>
  explicit Path(const Path<other_bytes_type>& source, configuration_type&... configuration)
    requires(__is_constructible(bytes_type, configuration_type&...))
      : Path(source.get_view(), configuration...) {}

  // Copies the complete native location and its terminator into selected Bytes storage. Explicit
  // construction prevents implicit allocation when a View is passed where an owning Path is
  // expected.
  template <typename... allocation_type>
  explicit Path(View::Path source, allocation_type&... allocation)
    requires(__is_constructible(bytes_type, allocation_type&...))
      : native(allocation...) {
    native.copy(source.get_view());
  }

  // Arena containers use this constructor to materialize a Path in their own Arena before the
  // source Arena can be reset.
  template <typename configuration_type>
    requires(__is_constructible(bytes_type, configuration_type&, const bytes_type&))
  Path(configuration_type& configuration, const Path& source)
      : native(configuration, source.native) {}

  // Resolves an anchored path in Global or Thread storage. After validation, the Path reserves at
  // least `reserved_capacity` bytes so later appends can reuse the allocation.
  static EXPORTED(PERIMORTEM) auto decode(Core::View::Bytes source, Count reserved_capacity = 0)
      -> Core::Storage::Option<Path>
    requires(
        __is_same(bytes_type, Memory::Global::Bytes) ||
        __is_same(bytes_type, Memory::Thread::Bytes));

  // Resolves an anchored path in the supplied Arena with the same capacity rule.
  static EXPORTED(PERIMORTEM) auto
      decode(Core::View::Bytes source, Memory::Allocator::Arena& arena, Count reserved_capacity = 0)
          -> Core::Storage::Option<Path>
    requires(__is_same(bytes_type, Memory::Managed::Bytes));

  // Decodes directly into caller storage. Keep source and destination disjoint. Invalid input or
  // insufficient capacity leaves the destination intact.
  static EXPORTED(PERIMORTEM) auto decode(Core::View::Bytes source, Core::Access::Bytes destination)
      -> Core::Storage::Option<View::Path>;

  // Returns the validated location as a filesystem View. The container retains its storage, so the
  // conversion does not copy or allocate bytes.
  auto get_view() const -> View::Path { return Native(native.get_view()); }

  operator View::Path() const { return get_view(); }

  // Identifies the source Arena during Managed container materialization so copying into another
  // Arena also copies the Path's byte storage.
  auto get_arena() const -> decltype(auto)
    requires requires(const bytes_type& bytes) { bytes.get_arena(); }
  {
    return native.get_arena();
  }

  // Appends a relative path in place. Leading and trailing separators are ignored.
  //
  // Returns False if the resulting path would be invalid and leaves the path unchanged. Empty input
  // succeeds without changing the path. The suffix may refer to this Path.
  EXPORTED(PERIMORTEM) auto append(Core::View::Bytes relative) -> Bool;

  // Removes up to `layers` from the path. `Count(-1)` moves directly to the filesystem root. Detach
  // stops at the root and keeps the buffer for later appends.
  EXPORTED(PERIMORTEM) auto detach(Count layers) -> void;

  template <typename other_bytes_type>
  auto operator==(const Path<other_bytes_type>& other) const -> Bool {
    return get_view() == other.get_view();
  }

 private:
  // Allow constructing Views with out View::Path being generally constructable from View::Bytes.
  class Native final : public View::Path {
   public:
    Native(Core::View::Bytes native) : View::Path(native) {}
  };

  Path(bytes_type&& native) : native(Core::Data::take(native)) {}

  bytes_type native;
};

}  // namespace Perimortem::System::Filesystem
