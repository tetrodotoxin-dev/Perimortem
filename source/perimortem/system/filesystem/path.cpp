// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/path.hpp"

#include <stdlib.h>

#include "perimortem/core/storage/pair.hpp"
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

#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Serialization;

#ifdef TOOLCHAIN_WINDOWS

static constexpr U8 native_separator = '\\';

#else

static constexpr U8 native_separator = '/';

#endif

static constexpr auto is_separator(U8 value) -> Bool {
  return value == '/' || value == '\\';
}

#ifdef TOOLCHAIN_WINDOWS

static auto get_root(View::Bytes source) -> View::Bytes {
  if (source.slice(0, 4) != "\\\\?\\"_view) {
    return {};
  }

  const Bool letter = (source[4] >= 'A' && source[4] <= 'Z') ||
                      (source[4] >= 'a' && source[4] <= 'z');
  if (letter && source[5] == ':' && source[6] == '\\') {
    return source.slice(0, 7);
  }

  return {};
}

#else

static auto get_root(View::Bytes source) -> View::Bytes {
  return source[0] == '/' ? source.slice(0, 1) : View::Bytes();
}

#endif

static auto valid_components(View::Bytes source) -> Bool {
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
static auto save_anchor(View::Bytes source, Storage::Bytes<512>& destination)
    -> void {
  const Count capacity = destination.get_size();
  if (source.is_empty()) {
    return;
  }

  if (!Encodings::Utf8::decode(source)) {
    return;
  }

#ifdef TOOLCHAIN_WINDOWS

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
    output[prefix_size + index] =
        is_separator(source[index]) ? native_separator : source[index];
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

static auto get_directory(View::Bytes source) -> View::Bytes {
  for (Count index = source.get_size(); index > 0; --index) {
    if (source[index - 1] == native_separator) {
      const Bool root = index == 1 || (index == 3 && source[1] == ':');
      return source.slice(0, root ? index : index - 1);
    }
  }

  return {};
}

#endif

static auto get_text(const Storage::Bytes<512>& source) -> View::Bytes {
  return View::NullTerminated(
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

  save_anchor(get_root(get_text(work)), root);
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
        View::NullTerminated(temporary_path, 512).get_view(), temporary);
  }

  if (get_text(temporary).is_empty()) {
    save_anchor("/tmp"_view, temporary);
  }

  const char* home_path = getenv("HOME");
  if (home_path && home_path[0] == '/') {
    save_anchor(View::NullTerminated(home_path, 512).get_view(), home);
  }

  if (get_text(home).is_empty()) {
    struct passwd record;
    struct passwd* selected = nullptr;
    const S32 error = getpwuid_r(
        geteuid(), &record, Data::cast<char>(buffer.get_access().get_data()),
        CppSize(buffer.get_size()), &selected);
    if (error == 0 && selected && record.pw_dir && record.pw_dir[0] == '/') {
      save_anchor(View::NullTerminated(record.pw_dir, 512).get_view(), home);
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

static auto get_anchors() -> const Storage::Vector<Storage::Bytes<512>, 5>& {
  static const auto anchors = capture_anchors();
  return anchors;
}

static constexpr Storage::Pair<View::Bytes, U8> anchor_prefixes[] = {
  {"[root]:"_view, 0}, {"[temp]:"_view, 1}, {"[home]:"_view, 2},
  {"[work]:"_view, 3}, {"[exec]:"_view, 4},
};

static constexpr U8 encoding_order[] = {1, 2, 3, 4, 0};

static auto trim_trailing_separators(View::Bytes source) -> View::Bytes {
  Count size = source.get_size();
  while (size > 0 && is_separator(source[size - 1])) {
    --size;
  }

  return source.slice(0, size);
}

static auto convert_native(View::Bytes base, View::Bytes components)
    -> Global::Bytes {
  Global::Bytes native(base);

  if (!components.is_empty()) {
    if (native.get_access().get_data()[native.get_size() - 1] !=
        native_separator) {
      native.append(native_separator);
    }

    for (Count index = 0; index < components.get_size(); ++index) {
      native.append(
          is_separator(components[index]) ? native_separator
                                          : components[index]);
    }
  }

  native.append(0);

  return native;
}

auto Filesystem::Path::decode(View::Bytes source) -> Storage::Option<Path> {
  if (!is_separator(source[7])) {
    return {};
  }

  const auto selected =
      Storage::Table<U8, anchor_prefixes>::find(source.slice(0, 7));
  const auto found = [](const U8& index) { return index; };
  const auto missing = [] { return U8(-1); };
  const U8 index = selected.visit(found, missing);
  if (index == U8(-1)) {
    return {};
  }

  if (!Encodings::Utf8::decode(source)) {
    return {};
  }

  for (Count index = 0; index < source.get_size(); ++index) {
    if (source[index] == 0) {
      return {};
    }
  }

  const auto base = get_text(get_anchors()[index]);
  if (base.is_empty()) {
    return {};
  }

  const auto components = trim_trailing_separators(source.slice(8));
  const Bool empty = components.is_empty();
  const Bool valid = empty || valid_components(components);
  if (!valid) {
    return {};
  }

  auto native = convert_native(base, components);
  return Path(Data::take(native));
}

auto Filesystem::Path::encode(Access::Bytes destination) const
    -> Storage::Option<View::Bytes> {
  const auto location = native.get_view().slice(0, native.get_size() - 1);
  const auto& anchors = get_anchors();
  U8 selected = U8(-1);
  Count selected_size = 0;
  for (const U8 index : encoding_order) {
    const auto root = get_text(anchors[index]);
    const Count size = root.get_size();
    const Count location_size = location.get_size();
    if (size == 0 || size > location_size || size <= selected_size) {
      continue;
    }

    if (location.slice(0, size) != root) {
      continue;
    }

    const U8 separator = native_separator;
    if (location_size > size && root[size - 1] != separator &&
        location[size] != separator) {
      continue;
    }

    selected = index;
    selected_size = size;
  }

  if (selected == U8(-1)) {
    return {};
  }

  Count start = selected_size;
  if (location[start] == native_separator) {
    ++start;
  }

  const Count prefix_size = anchor_prefixes[selected].key.get_size() + 1;
  const Count size = prefix_size + location.get_size() - start;
  if (size > destination.get_size()) {
    return {};
  }

  U8* output = destination.get_data();
  Data::copy(output, anchor_prefixes[selected].key.get_data(), prefix_size - 1);
  output[prefix_size - 1] = '/';
  for (Count index = start; index < location.get_size(); ++index) {
    output[prefix_size + index - start] =
        location[index] == native_separator ? U8('/') : location[index];
  }

  return destination.get_view().slice(0, size);
}

auto Filesystem::Path::get_native() const -> View::NullTerminated {
  return View::NullTerminated(
      Data::cast<const char>(native.get_view().get_data()), native.get_size());
}

auto Filesystem::Path::append(View::Bytes relative) -> Bool {
  relative = trim_trailing_separators(relative);
  while (is_separator(relative[0])) {
    relative = relative.slice(1);
  }

  if (relative.is_empty()) {
    return True;
  }

  if (!Encodings::Utf8::decode(relative)) {
    return False;
  }

  if (!valid_components(relative)) {
    return False;
  }

  native.resize(native.get_size() - 1);
  if (native.get_access().get_data()[native.get_size() - 1] !=
      native_separator) {
    native.append(native_separator);
  }

  const Count start = native.get_size();
  native.concat(relative);
  for (Count index = start; index < native.get_size(); ++index) {
    if (is_separator(native.get_view()[index])) {
      native.get_access().get_data()[index] = native_separator;
    }
  }

  native.append(0);

  return True;
}

auto Filesystem::Path::detach(Count layers) -> void {
  const auto location = native.get_view().slice(0, native.get_size() - 1);
  const Count root_size = get_root(location).get_size();
  Count size = location.get_size();

  // The documented fast path for setting the path to root. Seemed simpiler to
  // support than adding an entire clunky `clear` API or `set_to_root`.
  if (layers == Count(-1)) {
    size = root_size;
  }

  while (size > root_size && layers > 0) {
    --size;
    if (location[size] == native_separator) {
      --layers;
    }
  }

  if (size == location.get_size()) {
    return;
  }

  native.resize(size);
  native.append(0);
}

auto Filesystem::Path::get_parent() const -> Path {
  auto parent = *this;
  parent.detach(1);
  return parent;
}

auto Filesystem::Path::get_name() const -> View::Bytes {
  const auto location = native.get_view().slice(0, native.get_size() - 1);
  const Count root_size = get_root(location).get_size();
  if (location.get_size() == root_size) {
    return {};
  }

  Count start = location.get_size();
  while (start > root_size && location[start - 1] != native_separator) {
    --start;
  }

  return location.slice(start);
}

auto Filesystem::Path::get_extension() const -> View::Bytes {
  const auto name = get_name();
  const Count size = name.get_size();
  for (Count index = size; index > 0; --index) {
    if (name[index - 1] == '.' && index > 1 && index < size) {
      return name.slice(index);
    }
  }

  return {};
}
