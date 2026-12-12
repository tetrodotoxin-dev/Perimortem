// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/entry.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <errhandlingapi.h>
#include <fileapi.h>
#include <sdkddkver.h>
#include <windef.h>
#include <winerror.h>

// MoveFileExA with zero flags keeps the operation on one volume and preserves an existing target.
#include <winbase.h>

#elifdef TOOLCHAIN_LINUX

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>

#endif

using namespace Perimortem::Core;
using namespace Perimortem::System;

auto Filesystem::Entry::inspect(View::Path path) -> Storage::Result<Entry, Failure> {

#ifdef TOOLCHAIN_WINDOWS

  WIN32_FILE_ATTRIBUTE_DATA status;
  const Bool inspected = GetFileAttributesExA(path.get_native(), GetFileExInfoStandard, &status);
  if (!inspected) [[unlikely]] {
    const U32 error = GetLastError();
    const Bool missing = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    const auto reason = missing ? Failure::Reason::Missing : Failure::Reason::HostError;
    return Failure(reason, error);
  }

  const auto attributes = status.dwFileAttributes;
  const Kind kind = attributes & FILE_ATTRIBUTE_REPARSE_POINT ? Kind::Link
                    : attributes & FILE_ATTRIBUTE_DIRECTORY   ? Kind::Directory
                    : attributes & FILE_ATTRIBUTE_DEVICE      ? Kind::Other
                                                              : Kind::File;

  return Entry(path, kind);

#elifdef TOOLCHAIN_LINUX

  struct stat status;
  const S32 inspected = lstat(path.get_native(), &status);
  if (inspected != 0) [[unlikely]] {
    const S32 error = errno;
    const Bool missing = error == ENOENT || error == ENOTDIR;
    const auto reason = missing ? Failure::Reason::Missing : Failure::Reason::HostError;
    return Failure(reason, U32(error));
  }

  const Kind kind = S_ISLNK(status.st_mode)   ? Kind::Link
                    : S_ISDIR(status.st_mode) ? Kind::Directory
                    : S_ISREG(status.st_mode) ? Kind::File
                                              : Kind::Other;
  return Entry(path, kind);

#else

  return Failure(Failure::Reason::UnsupportedHost, 0);

#endif
}

auto Filesystem::Entry::rename(View::Path source, View::Path destination) -> Bool {

#ifdef TOOLCHAIN_WINDOWS

  return MoveFileExA(source.get_native(), destination.get_native(), 0) != 0;

#elifdef TOOLCHAIN_LINUX

  const S32 renamed = renameat2(
      AT_FDCWD, source.get_native(), AT_FDCWD, destination.get_native(), RENAME_NOREPLACE);
  return renamed == 0;

#else

  return False;

#endif
}
