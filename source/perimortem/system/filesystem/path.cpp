// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/path.hpp"

#include <stdlib.h>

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

static constexpr auto get_separator() -> U8 {

#ifdef TOOLCHAIN_WINDOWS

  return '\\';

#else

  return '/';

#endif
}

// Captured anchors have a bounded spelling. Reject overflow instead of
// retaining a truncated location that could select a different filesystem
// object.
static auto save_anchor(View::Bytes source, Storage::Bytes<512>& destination)
    -> void {
  if (source.is_empty() || source.get_size() >= destination.get_size()) {
    return;
  }

  if (!Encodings::Utf8::decode(source)) {
    return;
  }

  Data::copy(destination.get_data(), source.get_data(), source.get_size());
  destination[source.get_size()] = 0;
}

static auto get_text(const Storage::Bytes<512>& source) -> View::Bytes {
  return View::NullTerminated(
             Data::cast<const char>(source.get_data()), source.get_size())
      .get_view();
}

static auto get_directory(View::Bytes source) -> View::Bytes {
  for (Count index = source.get_size(); index > 0; --index) {
    if (source[index - 1] == '/' || source[index - 1] == '\\') {
      const Bool root = index == 1 || (index == 3 && source[1] == ':');
      return source.slice(0, root ? index : index - 1);
    }
  }

  return {};
}

#ifdef TOOLCHAIN_WINDOWS

static_assert(
    sizeof(wchar_t) == sizeof(U16) && alignof(wchar_t) == alignof(U16));

static auto utf16_to_utf8(
    View::Vector<U16> source,
    Storage::Bytes<512>& destination) -> void {
  Allocator::Arena arena;
  const auto copy = [&](const Encodings::Utf8& text) {
    save_anchor(text.get_view(), destination);
  };

  const auto invalid = [] {};
  Encodings::Utf8::from_utf16(arena, source).visit(copy, invalid);
}

static auto get_root(View::Bytes work) -> View::Bytes {
  const Bool extended = work.slice(0, 4) == "\\\\?\\"_view;
  const Count start = extended ? Count(4) : Count(0);
  const Bool letter = (work[start] >= 'A' && work[start] <= 'Z') ||
                      (work[start] >= 'a' && work[start] <= 'z');
  if (letter && work[start + 1] == ':' && work[start + 2] == get_separator()) {
    return work.slice(0, start + 3);
  }

  const Bool unc = extended ? work.slice(0, 8) == "\\\\?\\UNC\\"_view
                            : work.slice(0, 2) == "\\\\"_view;
  if (!unc) {
    return {};
  }

  const Count server_start = extended ? Count(8) : Count(2);
  Count server_end = server_start;
  while (server_end < work.get_size() && work[server_end] != get_separator()) {
    ++server_end;
  }

  if (server_end == server_start || server_end == work.get_size()) {
    return {};
  }

  Count share_end = server_end + 1;
  while (share_end < work.get_size() && work[share_end] != get_separator()) {
    ++share_end;
  }

  return share_end > server_end + 1 ? work.slice(0, share_end) : View::Bytes();
}

#else

static auto get_root(View::Bytes source) -> View::Bytes {
  return source[0] == '/' ? source.slice(0, 1) : View::Bytes();
}

#endif

static auto capture_anchors() -> Storage::Vector<Storage::Bytes<512>, 5> {
  Storage::Vector<Storage::Bytes<512>, 5> anchors;
  auto& root = anchors[0];
  auto& temporary = anchors[1];
  auto& home = anchors[2];
  auto& work = anchors[3];
  auto& executable_directory = anchors[4];

#ifdef TOOLCHAIN_WINDOWS

  // Windows writes U16 code units into the buffer. Copy each result into the
  // captured UTF-8 bytes before reusing that buffer.
  Storage::Vector<U16, 512> buffer;
  const U32 capacity = U32(buffer.get_size());
  U32 size =
      GetCurrentDirectoryW(capacity, Data::cast<wchar_t>(buffer.get_data()));
  if (size > 0 && size < capacity) {
    utf16_to_utf8(buffer.slice(0, size), work);
  }

  save_anchor(get_root(get_text(work)), root);
  size = GetTempPathW(capacity, Data::cast<wchar_t>(buffer.get_data()));
  if (size > 0 && size < capacity) {
    utf16_to_utf8(buffer.slice(0, size), temporary);
  }

  size = GetEnvironmentVariableW(
      L"USERPROFILE", Data::cast<wchar_t>(buffer.get_data()), capacity);
  if (size > 0 && size < capacity) {
    utf16_to_utf8(buffer.slice(0, size), home);
  }

  if (get_text(home).is_empty()) {
    const U32 drive_size = GetEnvironmentVariableW(
        L"HOMEDRIVE", Data::cast<wchar_t>(buffer.get_data()), capacity);
    if (drive_size > 0 && drive_size < capacity) {
      size = GetEnvironmentVariableW(
          L"HOMEPATH", Data::cast<wchar_t>(buffer.get_data() + drive_size),
          capacity - drive_size);
      if (size > 0 && size < capacity - drive_size) {
        utf16_to_utf8(buffer.slice(0, drive_size + size), home);
      }
    }
  }

  size = GetModuleFileNameW(
      nullptr, Data::cast<wchar_t>(buffer.get_data()), capacity);
  if (size > 0 && size < capacity) {
    Storage::Bytes<512> executable;
    utf16_to_utf8(buffer.slice(0, size), executable);
    save_anchor(get_directory(get_text(executable)), executable_directory);
  }

#elifdef TOOLCHAIN_LINUX

  Storage::Bytes<512> buffer;
  const auto* current =
      getcwd(Data::cast<char>(buffer.get_data()), CppSize(buffer.get_size()));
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
        geteuid(), &record, Data::cast<char>(buffer.get_data()),
        CppSize(buffer.get_size()), &selected);
    if (error == 0 && selected && record.pw_dir && record.pw_dir[0] == '/') {
      save_anchor(View::NullTerminated(record.pw_dir, 512).get_view(), home);
    }
  }

  const S64 size = readlink(
      "/proc/self/exe", Data::cast<char>(buffer.get_data()),
      CppSize(buffer.get_size()));
  if (size > 0 && Count(size) < buffer.get_size()) {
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

static constexpr Storage::Vector<View::Bytes, 5> anchor_prefixes = {
  {"[root]:/"_view, "[temp]:/"_view, "[home]:/"_view, "[work]:/"_view,
   "[exec]:/"_view}};

static auto trim_trailing_separators(View::Bytes source) -> View::Bytes {
  Count size = source.get_size();
  while (size > 0 &&
         (source[size - 1] == '/' || source[size - 1] == get_separator())) {
    --size;
  }

  return source.slice(0, size);
}

static auto valid_components(View::Bytes source) -> Bool {
  Count start = 0;
  for (Count index = 0; index <= source.get_size(); ++index) {
    if (index < source.get_size() && source[index] != '/' &&
        source[index] != get_separator()) {
      if (source[index] == 0) {
        return False;
      }

      continue;
    }

    const auto component = source.slice(start, index - start);
    if (component.is_empty() || component == "."_view ||
        component == ".."_view) {
      return False;
    }

    start = index + 1;
  }

  return True;
}

#ifdef TOOLCHAIN_WINDOWS

// Windows reserves 12 characters below MAX_PATH for directory creation.
// Add the extended prefix at that boundary. UTF-16 length determines the
// limit because a UTF-8 spelling can contain more bytes.
static auto set_extended_prefix(Global::Bytes& native) -> void {
  const auto location = native.get_view().slice(0, native.get_size() - 1);
  const Bool extended = location.slice(0, 4) == "\\\\?\\"_view;
  const Bool unc = extended ? location.slice(0, 8) == "\\\\?\\UNC\\"_view
                            : location.slice(0, 2) == "\\\\"_view;
  const Count start =
      extended ? (unc ? Count(8) : Count(4)) : (unc ? Count(2) : Count(0));
  Count wide_size = unc ? Count(2) : Count(0);
  for (Count index = start; index < location.get_size(); ++index) {
    if ((location[index] & 0xC0) != 0x80) {
      wide_size += location[index] >= 0xF0 ? Count(2) : Count(1);
    }
  }

  const Bool required = wide_size >= 248;
  if (extended == required) {
    return;
  }

  const Count extra = unc ? Count(6) : Count(4);
  if (required) {
    native.reframe(-S64(extra), native.get_size() + extra);

    const auto prefix = unc ? "\\\\?\\UNC\\"_view : "\\\\?\\"_view;
    Data::copy(native.get_data(), prefix.get_data(), prefix.get_size());
  } else {
    native.reframe(S64(extra), native.get_size() - extra);
    if (unc) {
      native.get_data()[0] = '\\';
      native.get_data()[1] = '\\';
    }
  }
}

#endif

static auto convert_native(View::Bytes base, View::Bytes components)
    -> Global::Bytes {
  Global::Bytes native(base);
  components = trim_trailing_separators(components);

#ifdef TOOLCHAIN_WINDOWS

  for (Count index = 0; index < native.get_size(); ++index) {
    if (native.get_data()[index] == '/') {
      native.get_data()[index] = get_separator();
    }
  }

#endif

  const Count root_size = get_root(native.get_view()).get_size();
  if (root_size == 0) {
    return {};
  }

  while (native.get_size() > root_size &&
         native.get_data()[native.get_size() - 1] == get_separator()) {
    native.resize(native.get_size() - 1);
  }

  if (!components.is_empty()) {
    if (native.get_data()[native.get_size() - 1] != get_separator()) {
      native.append(get_separator());
    }

    for (Count index = 0; index < components.get_size(); ++index) {
      native.append(
          components[index] == '/' ? get_separator() : components[index]);
    }
  }

  native.append(0);

#ifdef TOOLCHAIN_WINDOWS

  set_extended_prefix(native);

#endif

  return native;
}

auto Filesystem::Path::decode(View::Bytes source) -> Storage::Option<Path> {
  if (!Encodings::Utf8::decode(source)) {
    return {};
  }

  for (Count index = 0; index < source.get_size(); ++index) {
    if (source[index] == 0) {
      return {};
    }
  }

  View::Bytes base = source;
  View::Bytes components;
  for (Count index = 0; index < anchor_prefixes.get_size(); ++index) {
    const auto prefix = anchor_prefixes[index];
    if (source.slice(0, prefix.get_size()) == prefix) {
      base = get_text(get_anchors()[index]);
      components = source.slice(prefix.get_size());
      break;
    }
  }

  if (base.is_empty()) {
    return {};
  }

  auto native = convert_native(base, components);
  if (native.is_empty()) {
    return {};
  }

  const auto location = native.get_view().slice(0, native.get_size() - 1);
  Count start = get_root(location).get_size();

#ifdef TOOLCHAIN_WINDOWS

  if (location.slice(0, 8) == "\\\\?\\UNC\\"_view) {
    start = 8;
  } else if (location.slice(0, 2) == "\\\\"_view) {
    start = 2;
  }

#endif

  if (location[start] == get_separator()) {
    ++start;
  }

  const auto relative = location.slice(start);
  if (!relative.is_empty() && !valid_components(relative)) {
    return {};
  }

  return Path(Data::take(native));
}

auto Filesystem::Path::get_native() const -> View::NullTerminated {
  return View::NullTerminated(
      Data::cast<const char>(native.get_data()), native.get_size());
}

auto Filesystem::Path::append(View::Bytes relative) -> Bool {
  relative = trim_trailing_separators(relative);
  while (relative[0] == '/' || relative[0] == get_separator()) {
    relative = relative.slice(1);
  }

  if (relative.is_empty()) {
    return True;
  }

#ifdef TOOLCHAIN_WINDOWS

  if (relative[1] == ':') {
    return False;
  }

#endif

  if (!Encodings::Utf8::decode(relative)) {
    return False;
  }

  if (!valid_components(relative)) {
    return False;
  }

  native.resize(native.get_size() - 1);
  if (native.get_data()[native.get_size() - 1] != get_separator()) {
    native.append(get_separator());
  }

#ifdef TOOLCHAIN_WINDOWS

  const Count start = native.get_size();

#endif

  native.concat(relative);

#ifdef TOOLCHAIN_WINDOWS

  for (Count index = start; index < native.get_size(); ++index) {
    if (native.get_data()[index] == '/') {
      native.get_data()[index] = get_separator();
    }
  }

#endif

  native.append(0);

#ifdef TOOLCHAIN_WINDOWS

  set_extended_prefix(native);

#endif

  return True;
}

auto Filesystem::Path::get_parent() const -> Path {
  const auto location = native.get_view().slice(0, native.get_size() - 1);
  const Count root_size = get_root(location).get_size();
  if (location.get_size() == root_size) {
    return *this;
  }

  Count parent_size = location.get_size();
  while (parent_size > root_size) {
    --parent_size;
    if (location[parent_size] == get_separator()) {
      break;
    }
  }

  Global::Bytes parent(location.slice(0, parent_size));
  parent.append(0);

#ifdef TOOLCHAIN_WINDOWS

  set_extended_prefix(parent);

#endif

  return Path(Data::take(parent));
}

auto Filesystem::Path::get_name() const -> View::Bytes {
  const auto location = native.get_view().slice(0, native.get_size() - 1);
  const Count root_size = get_root(location).get_size();
  if (location.get_size() == root_size) {
    return {};
  }

  Count start = location.get_size();
  while (start > root_size && location[start - 1] != get_separator()) {
    --start;
  }

  return location.slice(start);
}

auto Filesystem::Path::get_extension() const -> View::Bytes {
  const auto name = get_name();
  for (Count index = name.get_size(); index > 0; --index) {
    if (name[index - 1] == '.' && index > 1 && index < name.get_size()) {
      return name.slice(index);
    }
  }

  return {};
}
