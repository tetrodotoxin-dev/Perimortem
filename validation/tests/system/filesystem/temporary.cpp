// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/filesystem/temporary.hpp"

#include <stdio.h>

#ifdef TOOLCHAIN_WINDOWS

#include <direct.h>

#elifdef TOOLCHAIN_LINUX

#include <unistd.h>

#endif

#include "perimortem/core/data.hpp"
#include "perimortem/system/filesystem/directory.hpp"
#include "perimortem/system/filesystem/file.hpp"
#include "perimortem/system/random.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Perimortem::Tests;

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

auto Perimortem::Tests::create_directory(Toolchain::Validation::Test::TestResult& result)
    -> Storage::Option<Filesystem::Path<>> {
  Storage::Option<Filesystem::Path<>> directory;
  const auto create = [&](Filesystem::Path<>& root) {
    char name[80];
    const S32 size =
        snprintf(name, sizeof(name), "perimortem-\xe7\x95\x8c-%016llx", Random::generate());
    ASSERT(size > 0);
    ASSERT(Count(size) < sizeof(name));
    ASSERT(root.append(View::Bytes(name[0], Count(size))));
    ASSERT(Filesystem::Directory::create(root));
    directory = Data::take(root);
  };

  const auto missing = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[temp]:/"_view).visit(create, missing);
  return directory;
}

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
  const auto remove = [](Filesystem::View::Path child, const Filesystem::Entry& entry) -> Bool {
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
