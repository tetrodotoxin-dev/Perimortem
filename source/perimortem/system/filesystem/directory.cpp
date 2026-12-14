// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/directory.hpp"

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"
#include "perimortem/system/filesystem/path.hpp"

#ifdef TOOLCHAIN_LINUX

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <sys/stat.h>
#include <unistd.h>

#elifdef TOOLCHAIN_WINDOWS

#include <errhandlingapi.h>
#include <fileapi.h>
#include <handleapi.h>
#include <sdkddkver.h>
#include <stddef.h>
#include <windef.h>
#include <winerror.h>

// FILE_FULL_DIR_INFO is declared in winbase.h. FindNextFileA can exhaust its fixed name array after
// UTF-8 expansion even when the filename fits NTFS. Handle queries return complete UTF-16 records
// in our supplied buffer, while CreateFileA still consumes the UTF-8 path directly.
#include <winbase.h>

#endif

using namespace Perimortem::Core;
using namespace Perimortem::Serialization;
using namespace Perimortem::System;

[[gnu::cold]] static auto log_failure(
    Filesystem::View::Path path,
    Perimortem::Core::View::Bytes stage,
    Perimortem::Core::View::Bytes detail_kind = Perimortem::Core::View::Bytes(),
    S64 detail = 0,
    Perimortem::Core::View::Bytes name = Perimortem::Core::View::Bytes()) -> void {
  const auto describe = [&](Diagnostics::Message& message) {
    const auto native = path.get_view();
    const Count path_size = native.get_size() - 1;
    const auto selected_path = native.slice(0, path_size < 512 ? path_size : Count(512));
    message << "System::Filesystem::Directory enumeration failed. path="_view << selected_path;
    if (selected_path.get_size() != path_size) {
      message << "..."_view;
    }

    message << " stage="_view << stage;
    if (!name.is_empty()) {
      const auto selected_name = name.slice(0, 128);
      message << " name="_view << selected_name;
      if (selected_name.get_size() != name.get_size()) {
        message << "..."_view;
      }
    }

    if (!detail_kind.is_empty()) {
      message << ' ' << detail_kind << '=' << detail;
    }
  };

  Diagnostics::Message::write<1024>(Diagnostics::Log::Level::Error, describe);
}

auto Filesystem::Directory::create(View::Path path) -> Bool {

#ifdef TOOLCHAIN_WINDOWS

  const Bool created = CreateDirectoryA(path.get_native(), nullptr);
  if (!created) {
    return False;
  }

#elifdef TOOLCHAIN_LINUX

  if (mkdir(path.get_native(), 0755) != 0) {
    return False;
  }

#else

  return False;

#endif

  return True;
}

auto Filesystem::Directory::open_or_create(View::Path path) -> Bool {
  const Bool created = create(path);
  if (created) {
    return created;
  }

  const auto is_directory = [](const Entry& observed) -> Bool {
    return observed.get_kind() == Entry::Kind::Directory;
  };

  const auto failed = [](Entry::Failure) { return False; };

  return Entry::inspect(path).visit(is_directory, failed);
}

auto Filesystem::Directory::remove(View::Path path) -> Bool {

#ifdef TOOLCHAIN_WINDOWS

  return RemoveDirectoryA(path.get_native()) != 0;

#elifdef TOOLCHAIN_LINUX

  return rmdir(path.get_native()) == 0;

#else

  return False;

#endif
}

class ListedPath final : public Filesystem::View::Path {
 public:
  ListedPath(Perimortem::Core::View::Bytes bytes) : Filesystem::View::Path(bytes) {}
};

template <typename callback_type>
static auto scan_directory(Filesystem::View::Path path, const callback_type& collect)
    -> Storage::Option<Filesystem::Directory::Error>;

auto Filesystem::Directory::list(
    View::Path path,
    Memory::Container::Resizable<Access::Bytes> output) -> Storage::Result<Entry, Error> {
  static_assert(__is_trivially_destructible(Entry));

  const auto clear = [&](Error error) -> Storage::Result<Entry, Error> {
    output.resize(0);
    return error;
  };

  // Store the entry slots before the path bytes. The extra slot holds the null entry at the end.
  Count slots = sizeof(Entry);
  Count paths = 0;
  const auto measure = [&](const Entry& entry) -> Bool {
    const Count path_size = entry.get_path().get_view().get_size();
    const Count remaining = Count::max - slots - paths;
    if (remaining < sizeof(Entry) || path_size > remaining - sizeof(Entry)) {
      return False;
    }

    slots += sizeof(Entry);
    paths += path_size;
    return True;
  };

  const auto populate = [&]() -> Storage::Result<Entry, Error> {
    const auto unavailable = []() -> Storage::Result<Entry, Error> { return Error::OutputStorage; };

    if (paths == 0) {
      const auto empty = [](Access::Bytes buffer) -> Storage::Result<Entry, Error> {
        if (!buffer.is_empty()) {
          return Error::OutputStorage;
        }

        return Entry();
      };

      return output.resize(0).visit(empty, unavailable);
    }

    const Count total_size = slots + paths;
    const auto fill = [&](Access::Bytes buffer) -> Storage::Result<Entry, Error> {
      U8* data = buffer.get_data();
      const Bool aligned = Data::bit_cast<CppSize>(data) % alignof(Entry) == 0;
      if (buffer.get_size() != total_size || !aligned) {
        return clear(Error::OutputStorage);
      }

      auto& first = Toolchain::Memory::Lifetime::construct<Entry>(data);
      auto* current = &first;
      Count entry_offset = 0;
      Count path_offset = slots;
      const auto write = [&](const Entry& entry) -> Bool {
        const auto native = entry.get_path().get_view();
        const Count path_size = native.get_size();
        if (entry_offset == slots - sizeof(Entry) || path_size > total_size - path_offset) {
          return False;
        }

        Data::copy(data + path_offset, native.get_data(), path_size);

        const ListedPath path_in_list(Core::View::Bytes(data[path_offset], path_size));
        entry_offset += sizeof(Entry);

        // Construct a null successor before linking to it. If the scan ends here, it terminates the
        // list. Otherwise the next child takes its place.
        auto& next = Toolchain::Memory::Lifetime::construct<Entry>(data + entry_offset);
        *current = Entry(path_in_list, entry.get_kind(), &next);
        current = &next;
        path_offset += path_size;
        return True;
      };

      const auto finish = [&]() -> Storage::Result<Entry, Error> { return first; };

      return scan_directory(path, write).visit(clear, finish);
    };

    const auto refused = [&] { return clear(Error::OutputStorage); };

    return output.resize(total_size).visit(fill, refused);
  };

  return scan_directory(path, measure).visit(clear, populate);
}

template <typename callback_type>
static auto scan_directory(Filesystem::View::Path path, const callback_type& collect)
    -> Storage::Option<Filesystem::Directory::Error> {
  using enum Filesystem::Directory::Error;

#ifdef TOOLCHAIN_WINDOWS

  const auto handle = CreateFileA(
      path.get_native(), FILE_LIST_DIRECTORY,
      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
      FILE_FLAG_BACKUP_SEMANTICS, nullptr);
  if (handle == INVALID_HANDLE_VALUE) [[unlikely]] {
    const U32 error = GetLastError();
    log_failure(path, "open"_view, "win32"_view, error);
    return HostError;
  }

  constexpr Count buffer_size = 4096;
  constexpr Count header_size = offsetof(FILE_FULL_DIR_INFO, FileName);
  static_assert(header_size % sizeof(U16) == 0);
  static_assert(sizeof(FILE_FULL_DIR_INFO::FileName[0]) == sizeof(U16));
  alignas(FILE_FULL_DIR_INFO) U16 buffer[buffer_size / sizeof(U16)];

  // Output resize can start another scan. Keep unread host records on the stack and copy each name
  // into the child Path before allowing the thread's UTF-8 buffer to be reused. Three bytes per
  // UTF-16 code unit cover the largest expansion.
  static thread_local U8 name_buffer[buffer_size * 3 / 2];

  Filesystem::Path<Perimortem::Memory::Thread::Bytes> child(path);
  Storage::Option<Filesystem::Directory::Error> failure;
  while (True) {
    const Bool received =
        GetFileInformationByHandleEx(handle, FileFullDirectoryInfo, buffer, U32(sizeof(buffer)));
    if (!received) {
      const U32 error = GetLastError();
      if (error != ERROR_NO_MORE_FILES) [[unlikely]] {
        log_failure(path, "read"_view, "win32"_view, error);
        failure = HostError;
      }

      break;
    }

    Count offset = 0;
    while (True) {
      if (offset > buffer_size - header_size || offset % sizeof(U16) != 0) [[unlikely]] {
        log_failure(path, "read"_view, "record_offset"_view, S64(offset));
        failure = HostError;
        break;
      }

      // Each record begins with a Windows header. Its trailing filename already occupies U16
      // storage and stays in the query buffer during conversion.
      FILE_FULL_DIR_INFO entry;
      Data::copy(Data::cast<U8>(&entry), Data::cast<const U8>(buffer) + offset, header_size);

      const Count name_bytes = entry.FileNameLength;
      const Count name_start = offset + header_size;
      if (name_bytes == 0 || name_bytes % sizeof(U16) != 0 || name_bytes > buffer_size - name_start)
          [[unlikely]] {
        log_failure(path, "decode_name"_view, "utf16_bytes"_view, name_bytes);
        failure = InvalidName;
        break;
      }

      const Count unit_count = name_bytes / sizeof(U16);

      const Perimortem::Core::View::Vector<U16> source(
          buffer[name_start / sizeof(U16)], unit_count);
      const auto encoded = Encodings::Utf8::from_utf16(source, Access::Bytes(name_buffer));
      const auto selected = [](const Encodings::Utf8& text) -> Perimortem::Core::View::Bytes {
        return text.get_view();
      };

      const auto rejected = [&](Encodings::Utf8::Failure error) -> Perimortem::Core::View::Bytes {
        if (error == Encodings::Utf8::Failure::InvalidUtf16) {
          log_failure(path, "decode_name"_view, "utf16_bytes"_view, name_bytes);
        } else {
          log_failure(path, "encode_name"_view, "buffer_bytes"_view, sizeof(name_buffer));
        }

        failure = InvalidName;
        return {};
      };

      const Perimortem::Core::View::Bytes name = encoded.visit(selected, rejected);
      if (failure) [[unlikely]] {
        break;
      }

      const Bool navigation = name == "."_view || name == ".."_view;
      if (!navigation) {
        if (!child.append(name)) [[unlikely]] {
          log_failure(path, "append"_view, "name_bytes"_view, name.get_size(), name);
          failure = InvalidName;
          break;
        }

        const U32 attributes = entry.FileAttributes;
        const auto kind = attributes & FILE_ATTRIBUTE_REPARSE_POINT ? Filesystem::Entry::Kind::Link
                          : attributes & FILE_ATTRIBUTE_DIRECTORY
                              ? Filesystem::Entry::Kind::Directory
                          : attributes & FILE_ATTRIBUTE_DEVICE ? Filesystem::Entry::Kind::Other
                                                               : Filesystem::Entry::Kind::File;
        const Filesystem::Entry observed(child, kind);
        const Bool retained = collect(observed);
        child.detach(1);
        if (!retained) {
          failure = OutputStorage;
          break;
        }
      }

      if (entry.NextEntryOffset == 0) {
        break;
      }

      offset += entry.NextEntryOffset;
    }

    if (failure) {
      break;
    }
  }

  const Bool closed = CloseHandle(handle);
  if (!closed) [[unlikely]] {
    const U32 error = GetLastError();
    log_failure(path, "close"_view, "win32"_view, error);
    return HostError;
  }

  return failure;

#elifdef TOOLCHAIN_LINUX

  const S32 handle = open(path.get_native(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (handle < 0) [[unlikely]] {
    const S32 error = errno;
    log_failure(path, "open"_view, "errno"_view, error);
    return HostError;
  }

  Filesystem::Path<Perimortem::Memory::Thread::Bytes> child(path);
  Storage::Option<Filesystem::Directory::Error> failure;
  constexpr Count name_offset = offsetof(dirent64, d_name);
  constexpr Count length_offset = offsetof(dirent64, d_reclen);
  alignas(U64) U8 buffer[4096];
  Count offset = 0;
  Count end = 0;
  while (true) {
    if (offset == end) {
      // Read into this scan's buffer so glibc does not allocate a DIR stream.
      const S64 received = getdents64(handle, buffer, sizeof(buffer));
      if (received == 0) {
        break;
      }

      if (received < 0) {
        const S32 error = errno;
        if (error == EINTR) {
          continue;
        }

        // Linux reports ENOENT when the opened directory is removed during the scan. Match the host
        // stream behavior and treat that as completion.
        if (error != ENOENT) [[unlikely]] {
          log_failure(path, "read"_view, "errno"_view, error);
          failure = HostError;
        }

        break;
      }

      offset = 0;
      end = Count(received);
    }

    const Count remaining = end - offset;
    if (remaining <= name_offset) [[unlikely]] {
      log_failure(path, "read"_view, "record_bytes"_view, S64(remaining));
      failure = HostError;
      break;
    }

    U16 length;
    Data::copy(Data::cast<U8>(&length), buffer + offset + length_offset, sizeof(length));
    if (length <= name_offset || length > remaining) [[unlikely]] {
      log_failure(path, "read"_view, "record_bytes"_view, length);
      failure = HostError;
      break;
    }

    const auto* text = Data::cast<const char>(buffer + offset + name_offset);
    const Count capacity = length - name_offset;
    const auto name = Perimortem::Core::View::NullTerminated(text, capacity).get_view();
    offset += length;
    if (name.is_empty() || name.get_size() == capacity) [[unlikely]] {
      log_failure(path, "read"_view, "name_bytes"_view, S64(capacity));
      failure = InvalidName;
      break;
    }

    const Bool navigation = name == "."_view || name == ".."_view;
    if (navigation) {
      continue;
    }

    // Linux permits literal backslashes in names. Portable Path input treats them as separators, so
    // forwarding such a name would select another path.
    Bool representable = True;
    for (Count index = 0; index < name.get_size(); ++index) {
      if (name[index] == '\\') {
        representable = False;
        break;
      }
    }

    if (!representable) [[unlikely]] {
      log_failure(path, "filename"_view, "name_bytes"_view, name.get_size(), name);
      failure = InvalidName;
      break;
    }

    if (!child.append(name)) [[unlikely]] {
      log_failure(path, "append"_view, "name_bytes"_view, name.get_size(), name);
      failure = InvalidName;
      break;
    }

    // Directory records may omit the kind. Inspect the final link itself and skip children that
    // disappear between reading the directory and inspecting the entry.
    const auto visit =
        [&](const Filesystem::Entry& observed) -> Storage::Option<Filesystem::Directory::Error> {
      if (!collect(observed)) {
        return OutputStorage;
      }

      return {};
    };

    const auto failed =
        [&](Filesystem::Entry::Failure error) -> Storage::Option<Filesystem::Directory::Error> {
      if (error.reason == Filesystem::Entry::Failure::Reason::Missing) {
        return {};
      }

      log_failure(child, "inspect"_view, "errno"_view, error.native_code);
      return HostError;
    };

    failure = Filesystem::Entry::inspect(child).visit(visit, failed);
    child.detach(1);
    if (failure) {
      break;
    }
  }

  const S32 closed = close(handle);
  if (closed != 0) [[unlikely]] {
    const S32 error = errno;
    log_failure(path, "close"_view, "errno"_view, error);
    return HostError;
  }

  return failure;

#else

  log_failure(path, "unsupported_host"_view);
  return UnsupportedHost;

#endif
}
