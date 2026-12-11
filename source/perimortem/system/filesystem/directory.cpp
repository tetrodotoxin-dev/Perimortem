// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/directory.hpp"

#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"

#ifdef TOOLCHAIN_LINUX

#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>

#elifdef TOOLCHAIN_WINDOWS

#include <errhandlingapi.h>
#include <fileapi.h>
#include <handleapi.h>
#include <sdkddkver.h>
#include <stddef.h>
#include <windef.h>
#include <winerror.h>

// FILE_FULL_DIR_INFO is declared in winbase.h. FindNextFileA can exhaust its
// fixed name array after UTF-8 expansion even when the filename fits NTFS.
// Handle queries return complete UTF-16 records in our supplied buffer, while
// CreateFileA still consumes the UTF-8 path directly.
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
    const auto native = path.get_native().get_view();
    const auto selected_path = native.slice(0, 512);
    message << "System::Filesystem::Directory enumeration failed. path="_view << selected_path;
    if (selected_path.get_size() != native.get_size()) {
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

  const auto native = path.get_native().get_view();
  const Bool created = CreateDirectoryA(Data::cast<const char>(native.get_data()), nullptr);
  if (!created) {
    return False;
  }

#elifdef TOOLCHAIN_LINUX

  const auto native = path.get_native().get_view();
  if (mkdir(Data::cast<const char>(native.get_data()), 0755) != 0) {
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

auto Filesystem::Directory::enumerate_entries(View::Path path, Callback& callback) -> Bool {

#ifdef TOOLCHAIN_WINDOWS

  const auto native = path.get_native().get_view();
  const auto handle = CreateFileA(
      Data::cast<const char>(native.get_data()), FILE_LIST_DIRECTORY,
      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
      FILE_FLAG_BACKUP_SEMANTICS, nullptr);
  if (handle == INVALID_HANDLE_VALUE) [[unlikely]] {
    const U32 error = GetLastError();
    log_failure(path, "open"_view, "win32"_view, error);
    return False;
  }

  constexpr Count buffer_size = 4096;
  constexpr Count header_size = offsetof(FILE_FULL_DIR_INFO, FileName);
  static_assert(header_size % sizeof(U16) == 0);
  static_assert(sizeof(FILE_FULL_DIR_INFO::FileName[0]) == sizeof(U16));
  alignas(FILE_FULL_DIR_INFO) U16 buffer[buffer_size / sizeof(U16)];

  // Recursive callbacks can leave unread records in this call's query buffer,
  // so that buffer must stay on the stack which eats up 4KB per stack frame.
  // The converted name however is copied into the child Path before the
  // callback runs. A nested enumeration can then overwrite this thread's UTF-8
  // buffer without changing the parent's child Path.
  //
  // Keeping the 6 KB UTF-8 buffer per thread removes it from every recursive
  // frame, but retains it until thread exit. The former 10 KB of buffers alone
  // could fill a 1 MB stack after about ~100 levels. With a 4 KB query buffer
  // per frame, that buffer-only limit is about ~250 levels. Callbacks and other
  // locals reduce the actual depth. The output reserves three bytes per UTF-16
  // code unit for the largest UTF-8 expansion.
  static thread_local U8 name_buffer[buffer_size * 3 / 2];

  // Reuse one child Path and its capacity across siblings. Each recursive
  // call owns another Path, so a callback cannot overwrite its parent's path.
  Path<Memory::Thread::Bytes> child(path);
  Bool succeeded = True;
  Bool active = True;
  while (True) {
    const Bool received =
        GetFileInformationByHandleEx(handle, FileFullDirectoryInfo, buffer, U32(sizeof(buffer)));
    if (!received) {
      const U32 error = GetLastError();
      if (error != ERROR_NO_MORE_FILES) [[unlikely]] {
        log_failure(path, "read"_view, "win32"_view, error);
        succeeded = False;
      }

      break;
    }

    Count offset = 0;
    while (True) {
      if (offset > buffer_size - header_size || offset % sizeof(U16) != 0) [[unlikely]] {
        log_failure(path, "read"_view, "record_offset"_view, S64(offset));
        succeeded = False;
        active = False;
        break;
      }

      // Each record begins with a Windows header. Its trailing filename already
      // occupies U16 storage and stays in the query buffer during conversion.
      FILE_FULL_DIR_INFO entry;
      Data::copy(Data::cast<U8>(&entry), Data::cast<const U8>(buffer) + offset, header_size);

      const Count name_bytes = entry.FileNameLength;
      const Count name_start = offset + header_size;
      if (name_bytes == 0 || name_bytes % sizeof(U16) != 0 || name_bytes > buffer_size - name_start)
          [[unlikely]] {
        log_failure(path, "decode_name"_view, "utf16_bytes"_view, name_bytes);
        succeeded = False;
        active = False;
        break;
      }

      const Count unit_count = name_bytes / sizeof(U16);

      const Perimortem::Core::View::Vector<U16> source(
          buffer[name_start / sizeof(U16)], unit_count);
      const auto encoded = Encodings::Utf8::from_utf16(source, Access::Bytes(name_buffer));
      const auto selected = [](const Encodings::Utf8& text) -> Perimortem::Core::View::Bytes {
        return text.get_view();
      };

      const auto rejected = [&](Encodings::Utf8::Failure failure) -> Perimortem::Core::View::Bytes {
        if (failure == Encodings::Utf8::Failure::InvalidUtf16) {
          log_failure(path, "decode_name"_view, "utf16_bytes"_view, name_bytes);
        } else {
          log_failure(path, "encode_name"_view, "buffer_bytes"_view, sizeof(name_buffer));
        }

        succeeded = False;
        return {};
      };

      const Perimortem::Core::View::Bytes name = encoded.visit(selected, rejected);
      if (!succeeded) [[unlikely]] {
        active = False;
        break;
      }

      const Bool navigation = name == "."_view || name == ".."_view;
      if (!navigation) {
        if (!child.append(name)) [[unlikely]] {
          log_failure(path, "append"_view, "name_bytes"_view, name.get_size(), name);
          succeeded = False;
          active = False;
          break;
        }

        const U32 attributes = entry.FileAttributes;
        const Entry::Kind kind = attributes & FILE_ATTRIBUTE_REPARSE_POINT ? Entry::Kind::Link
                                 : attributes & FILE_ATTRIBUTE_DIRECTORY   ? Entry::Kind::Directory
                                 : attributes & FILE_ATTRIBUTE_DEVICE      ? Entry::Kind::Other
                                                                           : Entry::Kind::File;
        const Count size =
            attributes & FILE_ATTRIBUTE_DIRECTORY ? Count(0) : Count(entry.EndOfFile.QuadPart);
        const Entry observed(kind, size);
        const Bool continued = callback.invoke(child, observed);
        child.detach(1);
        if (!continued) {
          active = False;
          break;
        }
      }

      if (entry.NextEntryOffset == 0) {
        break;
      }

      offset += entry.NextEntryOffset;
    }

    if (!active || !succeeded) {
      break;
    }
  }

  const Bool closed = CloseHandle(handle);
  if (!closed) [[unlikely]] {
    const U32 error = GetLastError();
    log_failure(path, "close"_view, "win32"_view, error);
    return False;
  }

  return succeeded;

#elifdef TOOLCHAIN_LINUX

  const auto native = path.get_native().get_view();
  auto* handle = opendir(Data::cast<const char>(native.get_data()));
  if (!handle) [[unlikely]] {
    const S32 error = errno;
    log_failure(path, "open"_view, "errno"_view, error);
    return False;
  }

  // Reuse one child Path and its capacity across siblings. Each recursive
  // call owns another Path, so a callback cannot overwrite its parent's path.
  Path<Memory::Thread::Bytes> child(path);
  Bool succeeded = True;
  while (true) {
    // `readdir` uses null for both completion and failure. A callback may have
    // changed `errno`, so clear it immediately before each host read.
    errno = 0;

    const auto* entry = readdir(handle);
    if (!entry) {
      if (errno != 0) [[unlikely]] {
        const S32 error = errno;
        log_failure(path, "read"_view, "errno"_view, error);
        succeeded = False;
      }

      break;
    }

    const auto name =
        Perimortem::Core::View::NullTerminated(entry->d_name, sizeof(entry->d_name)).get_view();
    const Bool navigation = name == "."_view || name == ".."_view;
    if (navigation) {
      continue;
    }

    // Linux permits literal backslashes in names. Portable Path input treats
    // them as separators, so forwarding such a name would select another path.
    Bool representable = True;
    for (Count index = 0; index < name.get_size(); ++index) {
      if (name[index] == '\\') {
        representable = False;
        break;
      }
    }

    if (!representable) [[unlikely]] {
      log_failure(path, "filename"_view, "name_bytes"_view, name.get_size(), name);
      succeeded = False;
      break;
    }

    if (!child.append(name)) [[unlikely]] {
      log_failure(path, "append"_view, "name_bytes"_view, name.get_size(), name);
      succeeded = False;
      break;
    }

    // `readdir` does not supply byte size or a reliable kind on every
    // filesystem. Observe without following the final link. Deletion between
    // these calls can be skipped without failing the directory.
    const auto visit = [&](const Entry& observed) { return callback.invoke(child, observed); };

    const auto failed = [&](Entry::Failure failure) {
      if (failure.reason == Entry::Failure::Reason::Missing) {
        return True;
      }

      log_failure(child, "inspect"_view, "errno"_view, failure.native_code);
      succeeded = False;
      return False;
    };

    const Bool continued = Entry::inspect(child).visit(visit, failed);
    child.detach(1);
    if (!continued) {
      break;
    }
  }

  const S32 closed = closedir(handle);
  if (closed != 0) [[unlikely]] {
    const S32 error = errno;
    log_failure(path, "close"_view, "errno"_view, error);
    return False;
  }

  return succeeded;

#else

  log_failure(path, "unsupported_host"_view);
  return False;

#endif
}
