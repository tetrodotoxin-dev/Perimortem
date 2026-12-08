// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/filesystem/temporary.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <direct.h>

#elifdef TOOLCHAIN_LINUX

#include <unistd.h>

#endif

#include "perimortem/core/data.hpp"
#include "perimortem/system/filesystem/file.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Perimortem::Tests;

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

auto Perimortem::Tests::remove_directory(Filesystem::View::Path path) -> Bool {

#ifdef TOOLCHAIN_WINDOWS

  const auto native = path.get_native().get_view();
  return _rmdir(Data::cast<const char>(native.get_data())) == 0;

#else

  const auto native = path.get_native().get_view();
  return rmdir(Data::cast<const char>(native.get_data())) == 0;

#endif

}

auto Perimortem::Tests::remove_tree(Filesystem::View::Path path) -> Bool {
  const auto remove = [](Filesystem::View::Path child,
                         const Filesystem::Entry& entry) -> Bool {
    if (entry.get_kind() == Filesystem::Entry::Kind::Directory) {
      return remove_tree(child);
    }

    return Filesystem::File::remove(child);
  };

  const Bool cleared = Filesystem::Directory::enumerate(path, remove);
  if (!cleared) {
    return False;
  }

  return remove_directory(path);
}

#endif
