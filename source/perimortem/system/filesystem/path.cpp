// Tetrodotoxin Project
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

#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/memory/container/resizable.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;
using namespace Perimortem::System;

static constexpr auto is_separator(U8 byte) -> Bool {
  return byte == '/' || byte == '\\';
}

static auto trim_separators(Perimortem::Core::View::Bytes source) -> Perimortem::Core::View::Bytes {
  Count end = source.get_size();
  while (end > 0 && is_separator(source[end - 1])) {
    --end;
  }

  Count start = 0;
  while (start < end && is_separator(source[start])) {
    ++start;
  }

  return source.slice(start, end - start);
}

static auto valid_components(View::Bytes source) -> Bool {
  if (source.is_empty()) {
    return True;
  }

  if (!Encodings::Utf8::decode(source)) {
    return False;
  }

  // This is portable path syntax, not a host filename query. Colons could select Windows streams,
  // and dot navigation would require resolving the location again after each append or detach.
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
    const Bool navigation = component == "."_view || component == ".."_view;
    if (empty || navigation) {
      return False;
    }

    start = index + 1;
  }

  return True;
}

static auto decode_path(
    View::Bytes source,
    Storage::Option<Access::Bytes> destination,
    const Container::Resizable<Access::Bytes>* storage,
    Count reserved_capacity = 0) -> Count {
  if (!is_separator(source[7])) {
    return 0;
  }

  const auto prefix = source.slice(0, 7);
  Perimortem::Core::View::Bytes root;
  for (const auto& anchor : Filesystem::Path<>::anchor_prefixes) {
    if (anchor.key == prefix) {
      root = Filesystem::View::Path::get_anchor(anchor.value);
      break;
    }
  }

  const auto tail = source.slice(8);
  const auto suffix = trim_separators(tail);
  const Bool leading_separator = is_separator(tail[0]);
  if (root.is_empty() || (!suffix.is_empty() && leading_separator)) {
    return 0;
  }

  if (!valid_components(suffix)) {
    return 0;
  }

  const Count root_size = root.get_size();
  const U8 separator = root[0];
  const Bool join = !suffix.is_empty() && root[root_size - 1] != separator;
  const Count start = root_size + Count(bool(join));
  const Count size = start + suffix.get_size() + 1;
  if (storage) {
    if (reserved_capacity > size) {
      if (!storage->forgetful_resize(reserved_capacity)) {
        return 0;
      }

      destination = storage->resize(size);
    } else {
      destination = storage->forgetful_resize(size);
    }
  }

  const auto write = [&](Access::Bytes bytes) -> Count {
    if (bytes.get_size() < size) {
      return 0;
    }

    U8* output = bytes.get_data();
    Data::copy(output, root.get_data(), root_size);
    if (join) {
      output[root_size] = separator;
    }

    for (Count index = 0; index < suffix.get_size(); ++index) {
      const U8 byte = suffix[index];
      output[start + index] = is_separator(byte) ? separator : byte;
    }

    output[size - 1] = 0;
    return size;
  };

  const auto missing = [] { return Count(0); };

  return destination.visit(write, missing);
}

static auto append_path(
    View::Bytes location,
    Container::Resizable<Access::Bytes> storage,
    View::Bytes relative) -> Bool {
  const auto suffix = trim_separators(relative);
  if (suffix.is_empty()) {
    return True;
  }

  if (!valid_components(suffix)) {
    return False;
  }

  const Count size = location.get_size() - 1;
  const U8 separator = location[0];
  const Bool join = location[size - 1] != separator;
  const Count start = size + Count(bool(join));
  const Count suffix_size = suffix.get_size();
  if (suffix_size >= Count::max - start) {
    return False;
  }

  // Resize preserves the path prefix. Save the offset of an aliased suffix so it can be read from
  // the new allocation if the buffer grows.
  const auto base = Data::bit_cast<CppSize>(location.get_data());
  const auto address = Data::bit_cast<CppSize>(suffix.get_data());
  const CppSize offset = address - base;
  const Bool aliases = offset < size;
  const Count required = start + suffix_size + 1;
  const auto write = [&](Access::Bytes resized) -> Bool {
    U8* output = resized.get_data();
    const U8* source = aliases ? output + offset : suffix.get_data();
    if (join) {
      output[size] = separator;
    }

    for (Count index = 0; index < suffix_size; ++index) {
      const U8 byte = source[index];
      output[start + index] = is_separator(byte) ? separator : byte;
    }

    output[required - 1] = 0;
    return True;
  };

  const auto missing = [] { return False; };

  return storage.resize(required).visit(write, missing);
}

static auto detach_path(
    View::Bytes location,
    Container::Resizable<Access::Bytes> storage,
    Count layers) -> void {
  const Count root_size = Filesystem::View::Path::get_root(location).get_size();
  const U8 separator = location[0];
  Count size = location.get_size() - 1;
  if (layers == Count::max) {
    size = root_size;
  }

  while (size > root_size && layers > 0) {
    --size;
    if (location[size] == separator) {
      --layers;
    }
  }

  const auto terminate = [size](Access::Bytes shortened) { shortened.get_data()[size] = 0; };

  const auto missing = [] {};

  storage.resize(size + 1).visit(terminate, missing);
}

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

#ifdef TOOLCHAIN_WINDOWS

static constexpr U8 host_separator = '\\';

#else

static constexpr U8 host_separator = '/';

#endif

// Captured anchors have a bounded spelling. Reject overflow instead of retaining a truncated
// location that could select a different filesystem object.
static auto save_anchor(Perimortem::Core::View::Bytes source, Storage::Bytes<512>& destination)
    -> void {
  const Count capacity = destination.get_size();
  if (source.is_empty()) {
    return;
  }

#ifdef TOOLCHAIN_WINDOWS

  // Keep every Windows anchor in extended drive form, including short paths. A later append can
  // then cross MAX_PATH without changing representation or depending on the machine's long path
  // opt-in. UNC shares have no portable root in this API and fail the drive check below.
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
  if (!valid_components(relative)) {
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
    output[prefix_size + index] = is_separator(source[index]) ? host_separator : source[index];
  }

  output[prefix_size + size] = 0;

#else

  if (source[0] != '/') {
    return;
  }

  // A Linux backslash belongs to the name itself. Treating a captured host location as portable
  // input would silently select a different directory.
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
  if (!valid_components(relative)) {
    return;
  }

  if (size >= capacity) {
    return;
  }

  Data::copy(destination.get_access().get_data(), source.get_data(), size);
  destination[size] = 0;

#endif
}

static auto get_directory(Perimortem::Core::View::Bytes source, Count root_size)
    -> Perimortem::Core::View::Bytes {
  for (Count index = source.get_size(); index > 0; --index) {
    if (source[index - 1] == host_separator) {
      return source.slice(0, index == root_size ? index : Count(index - 1));
    }
  }

  return {};
}

#endif

static auto get_text(const Storage::Bytes<512>& source) -> Perimortem::Core::View::Bytes {
  return Perimortem::Core::View::NullTerminated(
             Data::cast<const char>(source.get_view().get_data()), source.get_size())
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
      size = GetEnvironmentVariableA("HOMEPATH", data + drive_size, capacity - drive_size);
      if (size > 0 && size < capacity - drive_size) {
        save_anchor(buffer.slice(0, drive_size + size), home);
      }
    }
  }

  size = GetModuleFileNameA(nullptr, data, capacity);
  if (size > 0) {
    // GetModuleFileNameA retains the start of the path when its buffer is too small.
    const auto executable = buffer.slice(0, size);
    const Bool extended = executable.slice(0, 4) == "\\\\?\\"_view;
    const Count root_size = extended ? Count(7) : Count(3);
    const Count drive = root_size - 3;
    if (executable[drive + 1] == ':') {
      save_anchor(executable.slice(0, root_size), root);
      if (size < capacity) {
        save_anchor(get_directory(executable, root_size), executable_directory);
      }
    }
  }

#elifdef TOOLCHAIN_LINUX

  auto& root = anchors[0];
  auto& temporary = anchors[1];
  auto& home = anchors[2];
  auto& work = anchors[3];
  auto& executable_directory = anchors[4];

  Storage::Bytes<512> buffer;
  char* data = Data::cast<char>(buffer.get_access().get_data());
  const auto* current = getcwd(data, CppSize(buffer.get_size()));
  if (current) {
    save_anchor(get_text(buffer), work);
  }

  save_anchor("/"_view, root);

  const char* temporary_path = getenv("TMPDIR");
  if (temporary_path && temporary_path[0] == '/') {
    save_anchor(Perimortem::Core::View::NullTerminated(temporary_path, 512).get_view(), temporary);
  }

  if (get_text(temporary).is_empty()) {
    save_anchor("/tmp"_view, temporary);
  }

  const char* home_path = getenv("HOME");
  if (home_path && home_path[0] == '/') {
    save_anchor(Perimortem::Core::View::NullTerminated(home_path, 512).get_view(), home);
  }

  if (get_text(home).is_empty()) {
    struct passwd record;
    struct passwd* selected = nullptr;
    const S32 error = getpwuid_r(geteuid(), &record, data, CppSize(buffer.get_size()), &selected);
    if (error == 0 && selected && record.pw_dir && record.pw_dir[0] == '/') {
      save_anchor(Perimortem::Core::View::NullTerminated(record.pw_dir, 512).get_view(), home);
    }
  }

  const S64 size = readlink("/proc/self/exe", data, CppSize(buffer.get_size()));
  const Count measured = Count(size);
  const Count capacity = buffer.get_size();
  if (size > 0 && measured < capacity) {
    save_anchor(get_directory(buffer.get_view().slice(0, Count(size)), 1), executable_directory);
  }

#endif

  return anchors;
}

auto Filesystem::View::Path::get_anchor(U8 index) -> Perimortem::Core::View::Bytes {
  static const auto anchors = capture_anchors();
  return get_text(anchors[index]);
}

template <typename bytes_type>
auto Filesystem::Path<bytes_type>::decode(Core::View::Bytes source, Count reserved_capacity)
    -> Storage::Option<Path>
  requires(__is_same(bytes_type, Global::Bytes) || __is_same(bytes_type, Thread::Bytes))
{
  bytes_type native;
  const Container::Resizable<Access::Bytes> destination(native);
  if (!decode_path(source, {}, &destination, reserved_capacity)) {
    return {};
  }

  return Path(Data::take(native));
}

template <typename bytes_type>
auto Filesystem::Path<bytes_type>::decode(
    Core::View::Bytes source,
    Allocator::Arena& arena,
    Count reserved_capacity) -> Storage::Option<Path>
  requires(__is_same(bytes_type, Managed::Bytes))
{
  bytes_type native(arena);
  const Container::Resizable<Access::Bytes> destination(native);
  if (!decode_path(source, {}, &destination, reserved_capacity)) {
    return {};
  }

  return Path(Data::take(native));
}

template <typename bytes_type>
auto Filesystem::Path<bytes_type>::decode(Core::View::Bytes source, Access::Bytes destination)
    -> Storage::Option<View::Path> {
  const Count size = decode_path(source, destination, nullptr);
  if (size == 0) {
    return {};
  }

  return Native(Core::View::Bytes(destination.get_data()[0], size));
}

template <typename bytes_type>
auto Filesystem::Path<bytes_type>::append(Core::View::Bytes relative) -> Bool {
  return append_path(native.get_view(), native, relative);
}

template <typename bytes_type>
auto Filesystem::Path<bytes_type>::detach(Count layers) -> void {
  detach_path(native.get_view(), native, layers);
}

#ifdef TOOLCHAIN_WINDOWS

#define PATH_INSTANTIATION

#else

#define PATH_INSTANTIATION EXPORTED(PERIMORTEM)

#endif

// ELF needs visibility on the Path types to export the operations instantiated with them.
template class PATH_INSTANTIATION Filesystem::Path<Global::Bytes>;
template class PATH_INSTANTIATION Filesystem::Path<Thread::Bytes>;
template class PATH_INSTANTIATION Filesystem::Path<Managed::Bytes>;

#undef PATH_INSTANTIATION
