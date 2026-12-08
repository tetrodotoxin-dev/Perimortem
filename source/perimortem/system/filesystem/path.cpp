// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/path.hpp"

#include <stdlib.h>

#include "perimortem/core/storage/table.hpp"

#ifdef TOOLCHAIN_LINUX

#include <pwd.h>
#include <unistd.h>

#elifdef TOOLCHAIN_WINDOWS

#include <fileapi.h>
#include <libloaderapi.h>
#include <processenv.h>
#include <sdkddkver.h>

#endif

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Perimortem::Serialization;

static constexpr auto is_separator(U8 value) -> Bool {
  return value == '/' || value == '\\';
}

static auto valid_components(Perimortem::Core::View::Bytes source) -> Bool {
  // This is portable path syntax, not a host filename query. Colons could
  // select Windows streams, and dot navigation would require resolving the
  // location again after each append or detach.
  const Count size = source.get_size();
  Count start = 0;
  for (Count index = 0; index <= size; ++index) {
    const Bool separator = index == size || is_separator(source[index]);
    if (!separator) {
      if (source[index] == 0 || source[index] == ':') {
        return False;
      }

      continue;
    }

    const auto component = source.slice(start, index - start);
    const Bool empty = component.is_empty();
    if (empty || component == "."_view || component == ".."_view) {
      return False;
    }

    start = index + 1;
  }

  return True;
}

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

// Captured anchors have a bounded spelling. Reject overflow instead of
// retaining a truncated location that could select a different filesystem
// object.
static auto save_anchor(
    Perimortem::Core::View::Bytes source,
    Storage::Bytes<512>& destination) -> void {
  const Count capacity = destination.get_size();
  if (source.is_empty()) {
    return;
  }

  if (!Encodings::Utf8::decode(source)) {
    return;
  }

#ifdef TOOLCHAIN_WINDOWS

  // Keep every Windows anchor in extended drive form, including short paths.
  // A later append can then cross MAX_PATH without changing representation or
  // depending on the machine's long path opt-in. UNC shares have no portable
  // root in this API and fail the drive check below.
  const Bool extended = source.slice(0, 4) == "\\\\?\\"_view;
  const Count start = extended ? Count(4) : Count(0);
  const Bool letter = (source[start] >= 'A' && source[start] <= 'Z') ||
                      (source[start] >= 'a' && source[start] <= 'z');
  const Bool separator = is_separator(source[start + 2]);
  if (!letter || source[start + 1] != ':' || !separator) {
    return;
  }

  Count size = source.get_size();
  while (size > start + 3 && is_separator(source[size - 1])) {
    --size;
  }

  const auto relative = source.slice(start + 3, size - start - 3);
  const Bool empty = relative.is_empty();
  const Bool valid = empty || valid_components(relative);
  if (!valid) {
    return;
  }

  const Count prefix_size = extended ? Count(0) : Count(4);
  if (size + prefix_size >= capacity) {
    return;
  }

  U8* output = destination.get_access().get_data();
  if (!extended) {
    Data::copy(output, "\\\\?\\"_view.get_data(), 4);
  }

  for (Count index = 0; index < size; ++index) {
    output[prefix_size + index] = is_separator(source[index])
                                      ? Filesystem::Path<>::native_separator
                                      : source[index];
  }

  output[prefix_size + size] = 0;

#else

  if (source[0] != '/') {
    return;
  }

  // A Linux backslash belongs to the name itself. Treating a captured host
  // location as portable input would silently select a different directory.
  for (Count index = 0; index < source.get_size(); ++index) {
    if (source[index] == '\\') {
      return;
    }
  }

  Count size = source.get_size();
  while (size > 1 && source[size - 1] == '/') {
    --size;
  }

  const auto relative = source.slice(1, size - 1);
  const Bool empty = relative.is_empty();
  const Bool valid = empty || valid_components(relative);
  if (!valid) {
    return;
  }

  if (size >= capacity) {
    return;
  }

  Data::copy(destination.get_access().get_data(), source.get_data(), size);
  destination[size] = 0;

#endif

}

static auto get_directory(Perimortem::Core::View::Bytes source)
    -> Perimortem::Core::View::Bytes {
  for (Count index = source.get_size(); index > 0; --index) {
    if (source[index - 1] == Filesystem::Path<>::native_separator) {
      const Bool root = index == 1 || (index == 3 && source[1] == ':');
      return source.slice(0, root ? index : index - 1);
    }
  }

  return {};
}

#endif

static auto get_text(const Storage::Bytes<512>& source)
    -> Perimortem::Core::View::Bytes {
  return Perimortem::Core::View::NullTerminated(
             Data::cast<const char>(source.get_view().get_data()),
             source.get_size())
      .get_view();
}

static auto capture_anchors() -> Storage::Vector<Storage::Bytes<512>, 5> {
  Storage::Vector<Storage::Bytes<512>, 5> anchors;

#ifdef TOOLCHAIN_WINDOWS

  auto& root = anchors[0];
  auto& temporary = anchors[1];
  auto& home = anchors[2];
  auto& work = anchors[3];
  auto& executable_directory = anchors[4];

  Storage::Bytes<512> buffer;
  char* data = Data::cast<char>(buffer.get_access().get_data());
  const U32 capacity = U32(buffer.get_size());
  U32 size = GetCurrentDirectoryA(capacity, data);
  if (size > 0 && size < capacity) {
    save_anchor(buffer.slice(0, size), work);
  }

  save_anchor(Filesystem::View::Path::get_root(get_text(work)), root);
  size = GetTempPathA(capacity, data);
  if (size > 0 && size < capacity) {
    save_anchor(buffer.slice(0, size), temporary);
  }

  size = GetEnvironmentVariableA("USERPROFILE", data, capacity);
  if (size > 0 && size < capacity) {
    save_anchor(buffer.slice(0, size), home);
  }

  if (get_text(home).is_empty()) {
    const U32 drive_size = GetEnvironmentVariableA("HOMEDRIVE", data, capacity);
    if (drive_size > 0 && drive_size < capacity) {
      size = GetEnvironmentVariableA(
          "HOMEPATH", data + drive_size, capacity - drive_size);
      if (size > 0 && size < capacity - drive_size) {
        save_anchor(buffer.slice(0, drive_size + size), home);
      }
    }
  }

  size = GetModuleFileNameA(nullptr, data, capacity);
  if (size > 0 && size < capacity) {
    save_anchor(get_directory(buffer.slice(0, size)), executable_directory);
  }

#elifdef TOOLCHAIN_LINUX

  auto& root = anchors[0];
  auto& temporary = anchors[1];
  auto& home = anchors[2];
  auto& work = anchors[3];
  auto& executable_directory = anchors[4];

  Storage::Bytes<512> buffer;
  const auto* current = getcwd(
      Data::cast<char>(buffer.get_access().get_data()),
      CppSize(buffer.get_size()));
  if (current) {
    save_anchor(get_text(buffer), work);
  }

  save_anchor("/"_view, root);

  const char* temporary_path = getenv("TMPDIR");
  if (temporary_path && temporary_path[0] == '/') {
    save_anchor(
        Perimortem::Core::View::NullTerminated(temporary_path, 512).get_view(),
        temporary);
  }

  if (get_text(temporary).is_empty()) {
    save_anchor("/tmp"_view, temporary);
  }

  const char* home_path = getenv("HOME");
  if (home_path && home_path[0] == '/') {
    save_anchor(
        Perimortem::Core::View::NullTerminated(home_path, 512).get_view(),
        home);
  }

  if (get_text(home).is_empty()) {
    struct passwd record;
    struct passwd* selected = nullptr;
    const S32 error = getpwuid_r(
        geteuid(), &record, Data::cast<char>(buffer.get_access().get_data()),
        CppSize(buffer.get_size()), &selected);
    if (error == 0 && selected && record.pw_dir && record.pw_dir[0] == '/') {
      save_anchor(
          Perimortem::Core::View::NullTerminated(record.pw_dir, 512).get_view(),
          home);
    }
  }

  const S64 size = readlink(
      "/proc/self/exe", Data::cast<char>(buffer.get_access().get_data()),
      CppSize(buffer.get_size()));
  const Count measured = Count(size);
  const Count capacity = buffer.get_size();
  if (size > 0 && measured < capacity) {
    save_anchor(
        get_directory(buffer.get_view().slice(0, Count(size))),
        executable_directory);
  }

#endif

  return anchors;
}

auto Filesystem::View::Path::get_anchor(U8 index)
    -> Perimortem::Core::View::Bytes {
  // Keeping capture outside the owning template gives every allocator type
  // the same roots. First use avoids startup work for unused filesystem code.
  // Later working directory or environment changes do not retarget old Paths.
  static const auto anchors = capture_anchors();
  return get_text(anchors[index]);
}

static auto trim_trailing_separators(Perimortem::Core::View::Bytes source)
    -> Perimortem::Core::View::Bytes {
  Count size = source.get_size();
  while (size > 0 && is_separator(source[size - 1])) {
    --size;
  }

  return source.slice(0, size);
}

auto perimortem_filesystem_path_prepare(perimortem_view_bytes input)
    -> perimortem_filesystem_path_parts {
  const Perimortem::Core::View::Bytes source(input);
  // All supported prefixes have seven bytes before their separator. Bytes
  // indexing returns zero outside its range, so short inputs fail this check
  // before anchor capture or allocation is needed.
  if (!is_separator(source[7])) {
    return {};
  }

  const auto selected =
      Storage::Table<U8, Filesystem::Path<>::anchor_prefixes>::find(
          source.slice(0, 7));
  const auto found = [](const U8& index) { return index; };
  const auto missing = [] { return U8(-1); };
  const U8 index = selected.visit(found, missing);
  if (index == U8(-1)) {
    return {};
  }

  if (!Encodings::Utf8::decode(source)) {
    return {};
  }

  // UTF-8 text can contain zero, but the native APIs consume a terminated
  // string. Reject it here so a host call cannot silently select a shorter
  // path.
  for (Count index = 0; index < source.get_size(); ++index) {
    if (source[index] == 0) {
      return {};
    }
  }

  const auto base = Filesystem::View::Path::get_anchor(index);
  if (base.is_empty()) {
    return {};
  }

  const auto components = trim_trailing_separators(source.slice(8));
  const Bool empty = components.is_empty();
  const Bool valid = empty || valid_components(components);
  if (!valid) {
    return {};
  }

  return perimortem_filesystem_path_parts(base, components);
}

static auto prepare_suffix(Perimortem::Core::View::Bytes relative)
    -> Storage::Option<Perimortem::Core::View::Bytes> {
  relative = trim_trailing_separators(relative);
  while (is_separator(relative[0])) {
    relative = relative.slice(1);
  }

  if (relative.is_empty()) {
    return relative;
  }

  if (!Encodings::Utf8::decode(relative)) {
    return {};
  }

  if (!valid_components(relative)) {
    return {};
  }

  return relative;
}

auto perimortem_filesystem_path_prepare_append(
    perimortem_filesystem_view_path path,
    perimortem_view_bytes input) -> perimortem_filesystem_path_parts {
  const Perimortem::Core::View::Bytes root(path.native);
  if (root.is_empty()) {
    return {};
  }

  const auto selected = [&](Perimortem::Core::View::Bytes suffix) {
    return perimortem_filesystem_path_parts(root, suffix);
  };

  const auto invalid = []() -> perimortem_filesystem_path_parts { return {}; };
  return prepare_suffix(Perimortem::Core::View::Bytes(input))
      .visit(selected, invalid);
}

auto perimortem_filesystem_path_write(
    perimortem_filesystem_path_parts parts,
    perimortem_access_bytes output) -> perimortem_filesystem_view_path {
  const Perimortem::Core::View::Bytes root(parts.root);
  const Perimortem::Core::View::Bytes suffix(parts.suffix);
  Access::Bytes destination(output);
  const Count root_size = root.get_size();
  const Count capacity = destination.get_size();
  if (root_size == 0 || root_size >= capacity) {
    return {};
  }

  const Count suffix_size = suffix.get_size();
  const Bool separator =
      suffix_size != 0 &&
      root[root_size - 1] != Filesystem::Path<>::native_separator;
  const Count start = root_size + (separator ? Count(1) : Count(0));
  if (suffix_size >= capacity - start) {
    return {};
  }

  // Native storage is reserved before writing, so this pass only copies and
  // converts separators. Root may already occupy the destination, and append
  // may place its suffix at the final position. Neither case needs a new
  // buffer.
  U8* data = destination.get_data();
  if (data != root.get_data()) {
    Data::move(data, root.get_data(), root_size);
  }

  if (separator) {
    data[root_size] = Filesystem::Path<>::native_separator;
  }

  for (Count index = 0; index < suffix_size; ++index) {
    const U8 byte = suffix[index];
    data[start + index] =
        is_separator(byte) ? Filesystem::Path<>::native_separator : byte;
  }

  data[start + suffix_size] = 0;
  return {destination.get_view().slice(0, start + suffix_size)};
}

static auto get_parent_size(
    Perimortem::Core::View::Bytes location,
    Count layers) -> Count {
  const Count root_size = Filesystem::View::Path::get_root(location).get_size();
  Count size = location.get_size();

  // The documented fast path for setting the path to root. Seemed simpiler to
  // support than adding an entire clunky `clear` API or `set_to_root`.
  if (layers == Count(-1)) {
    size = root_size;
  }

  while (size > root_size && layers > 0) {
    --size;
    if (location[size] == Filesystem::Path<>::native_separator) {
      --layers;
    }
  }

  return size;
}

auto perimortem_filesystem_path_detach(
    perimortem_access_bytes input,
    Count layers) -> perimortem_filesystem_view_path {
  Access::Bytes storage(input);
  if (storage.is_empty()) {
    return {};
  }

  const auto location = storage.get_view().slice(0, storage.get_size() - 1);
  const Count size = get_parent_size(location, layers);
  storage.get_data()[size] = 0;
  return {location.slice(0, size)};
}
