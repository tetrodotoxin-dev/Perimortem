// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/entry.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <fileapi.h>
#include <sdkddkver.h>

#elifdef TOOLCHAIN_LINUX

#include <sys/stat.h>

#endif

using namespace Perimortem::Core;
using namespace Perimortem::System;

auto Filesystem::Entry::inspect(View::Path path) -> Entry {

#ifdef TOOLCHAIN_WINDOWS

  const auto native = path.get_native().get_view();
  WIN32_FILE_ATTRIBUTE_DATA status;
  const Bool inspected = GetFileAttributesExA(
      Data::cast<const char>(native.get_data()), GetFileExInfoStandard, &status);
  if (!inspected) {
    return {};
  }

  const auto attributes = status.dwFileAttributes;
  const Kind kind = attributes & FILE_ATTRIBUTE_REPARSE_POINT ? Kind::Link
                    : attributes & FILE_ATTRIBUTE_DIRECTORY   ? Kind::Directory
                    : attributes & FILE_ATTRIBUTE_DEVICE      ? Kind::Other
                                                              : Kind::File;

  // Windows leaves directory size undefined, so report zero for those records.
  const Count size = attributes & FILE_ATTRIBUTE_DIRECTORY
                         ? Count(0)
                         : (Count(status.nFileSizeHigh) << 32) | Count(status.nFileSizeLow);
  return Entry(kind, size);

#elifdef TOOLCHAIN_LINUX

  const auto native = path.get_native().get_view();
  struct stat status;
  const S32 inspected = lstat(Data::cast<const char>(native.get_data()), &status);
  if (inspected != 0) {
    return {};
  }

  const Kind kind = S_ISLNK(status.st_mode)   ? Kind::Link
                    : S_ISDIR(status.st_mode) ? Kind::Directory
                    : S_ISREG(status.st_mode) ? Kind::File
                                              : Kind::Other;
  const Count size = status.st_size > 0 ? Count(status.st_size) : Count(0);
  return Entry(kind, size);

#else

  return {};

#endif
}
