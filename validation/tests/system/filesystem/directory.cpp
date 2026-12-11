// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/directory.hpp"

#include <stdio.h>

#include "toolchain/validation/test.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <processenv.h>

#elifdef TOOLCHAIN_LINUX

#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

#endif

#include "perimortem/memory/global/set.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/memory/managed/vector.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/memory/thread/vector.hpp"
#include "perimortem/system/filesystem/file.hpp"
#include "validation/tests/log.hpp"
#include "validation/tests/system/filesystem/temporary.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Tests;
using namespace Toolchain::Validation;

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

static Harness SystemDirectory = {
  .name = "System::Filesystem::Directory",
  .setup = Log::begin,
  .teardown = Log::end,
};

VALIDATION_TEST(SystemDirectory, tree) {
  Thread::Vector<Filesystem::Path<>> retained;

  Allocator::Arena arena;
  Managed::Vector<Filesystem::Path<Managed::Bytes>> managed(arena);

  const auto exercise = [&](const Filesystem::Path<>& directory) {
    EXPECT_NOT(Filesystem::Directory::create(directory));
    EXPECT(Filesystem::Directory::open_or_create(directory));
    EXPECT(Filesystem::Directory::list(directory, retained));
    EXPECT(retained.is_empty());

    // Branches precede enough files to refill Windows' 4 KB query buffer.
    // Recursing while parent records remain also exercises its shared scratch.
    for (Count index = 0; index < 3; ++index) {
      auto branch = directory;
      char name[32];
      const S32 size = snprintf(name, sizeof(name), "branch-%llu", index);
      ASSERT(size > 0);
      ASSERT(Count(size) < sizeof(name));
      ASSERT(branch.append(View::Bytes(name[0], Count(size))));
      ASSERT(Filesystem::Directory::create(branch));
      ASSERT(branch.append("🐡.txt"_view));
      ASSERT(Filesystem::File::write("x"_view, branch));
    }

    constexpr Count file_count = 96;
    for (Count index = 0; index < file_count; ++index) {
      char name[32];
      const S32 size = snprintf(name, sizeof(name), "item-%llu.txt", index);
      ASSERT(size > 0);
      ASSERT(Count(size) < sizeof(name));

      auto file = directory;
      ASSERT(file.append(View::Bytes(name[0], Count(size))));
      ASSERT(Filesystem::File::write({}, file));
    }

#ifdef TOOLCHAIN_WINDOWS

    const Count expected_size = 0;

#else

    struct stat native_entry;
    const auto native = directory.get_view().get_native().get_view();
    ASSERT_EQ(lstat(Data::cast<const char>(native.get_data()), &native_entry), 0);
    const Count expected_size = Count(native_entry.st_size);

#endif

    const auto inspect_root = [&](const Filesystem::Entry& entry) {
      EXPECT_EQ(entry.get_kind(), Filesystem::Entry::Kind::Directory);
      EXPECT_EQ(entry.get_size(), expected_size);
    };

    const auto rejected = [&](Filesystem::Entry::Failure) { EXPECT(False); };

    Filesystem::Entry::inspect(directory).visit(inspect_root, rejected);

    Global::Set<Global::Bytes> observed;
    Count branches = 0;
    Count leaves = 0;
    Bool unique_names = True;
    Bool file_sizes_match = True;
    Bool children_match = True;
    Bool paths_stable = True;
    Bool kinds_match = True;
    const auto inspect = [&](Filesystem::View::Path path, const Filesystem::Entry& entry) -> Bool {
      const Bool unique = observed.insert(Global::Bytes(path.get_name()));
      unique_names = unique && unique_names;
      if (entry.get_kind() == Filesystem::Entry::Kind::File) {
        const Bool empty = entry.get_size() == 0;
        file_sizes_match = empty && file_sizes_match;
        return True;
      }

      if (entry.get_kind() != Filesystem::Entry::Kind::Directory) {
        kinds_match = False;
        return False;
      }

      ++branches;

      const Filesystem::Path<Thread::Bytes> retained_path(path);
      const auto leaf = [&](Filesystem::View::Path file,
                            const Filesystem::Entry& metadata) -> Bool {
        const Bool name_matches = file.get_name() == "\xf0\x9f\x90\xa1.txt"_view;
        const Bool kind_matches = metadata.get_kind() == Filesystem::Entry::Kind::File;
        const Bool size_matches = metadata.get_size() == 1;
        children_match = children_match && name_matches && kind_matches && size_matches;
        ++leaves;
        return True;
      };

      const Bool complete = Filesystem::Directory::enumerate(path, leaf);
      children_match = complete && children_match;

      const Bool unchanged = path == retained_path.get_view();
      const Bool same_kind = entry.get_kind() == Filesystem::Entry::Kind::Directory;
      paths_stable = unchanged && paths_stable;
      kinds_match = same_kind && kinds_match;
      return True;
    };

    EXPECT(Filesystem::Directory::enumerate(directory, inspect));
    EXPECT(unique_names);
    EXPECT(file_sizes_match);
    EXPECT(children_match);
    EXPECT(paths_stable);
    EXPECT(kinds_match);
    EXPECT_EQ(observed.get_size(), file_count + 3);
    EXPECT_EQ(branches, Count(3));
    EXPECT_EQ(leaves, Count(3));
    for (Count index = 0; index < file_count; ++index) {
      char name[32];
      const S32 size = snprintf(name, sizeof(name), "item-%llu.txt", index);
      ASSERT(size > 0);
      EXPECT(observed.contains(Global::Bytes(View::Bytes(name[0], Count(size)))));
    }

    Count stopped = 0;
    const auto stop = [&](Filesystem::View::Path, const Filesystem::Entry&) -> Bool {
      ++stopped;
      return False;
    };

    EXPECT(Filesystem::Directory::enumerate(directory, stop));
    EXPECT_EQ(stopped, Count(1));

    retained.insert(directory);
    ASSERT(Filesystem::Directory::list(directory, retained));
    EXPECT_EQ(retained.get_size(), file_count + 4);
    EXPECT_EQ(retained.get_view().get_data()[0], directory);

    Global::Set<Global::Bytes> listed;
    for (Count index = 1; index < retained.get_size(); ++index) {
      const auto name = retained.get_view().get_data()[index].get_view().get_name();
      EXPECT(listed.insert(Global::Bytes(name)));
      EXPECT(observed.contains(Global::Bytes(name)));
    }

    const Filesystem::Path<Managed::Bytes> managed_root(directory, arena);
    ASSERT(Filesystem::Directory::list(managed_root, managed, arena));
    ASSERT_EQ(managed.get_size(), file_count + 3);
    EXPECT_EQ(&managed.get_view().get_data()[0].get_arena(), &arena);
  };

  with_directory(exercise, result);
  ASSERT_EQ(retained.get_size(), Count(100));
  for (Count index = 1; index < retained.get_size(); ++index) {
    auto parent = retained.get_view().get_data()[index];
    parent.detach(1);
    EXPECT_EQ(parent, retained.get_view().get_data()[0]);
  }

  ASSERT_EQ(managed.get_size(), Count(99));
  EXPECT_NOT(managed.get_view().get_data()[0].get_view().get_name().is_empty());
}

VALIDATION_TEST(SystemDirectory, changes) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    Thread::Vector<Filesystem::Path<>> files;
    for (U32 index = 0; index < 16; ++index) {
      char name[32];
      const S32 size = snprintf(name, sizeof(name), "removed-%u", index);
      ASSERT(size > 0);

      auto file = directory;
      ASSERT(file.append(View::Bytes(name[0], Count(size))));
      ASSERT(Filesystem::File::write({}, file));
      files.insert(Data::take(file));
    }

    Count callbacks = 0;
    Bool removed = True;
    const auto remove = [&](Filesystem::View::Path, const Filesystem::Entry&) -> Bool {
      ++callbacks;
      if (callbacks == 1) {
        for (Count index = 0; index < files.get_size(); ++index) {
          const Bool applied = Filesystem::File::remove(files.get_view().get_data()[index]);
          removed = applied && removed;
        }
      }

      return True;
    };

    EXPECT(Filesystem::Directory::enumerate(directory, remove));
    EXPECT(removed);
    EXPECT(callbacks >= 1);
    EXPECT(callbacks <= files.get_size());

    Thread::Vector<Filesystem::Path<>> output;
    EXPECT(Filesystem::Directory::list(directory, output));
    EXPECT(output.is_empty());
    output.insert(directory);

    auto gone = directory;
    ASSERT(gone.append("gone"_view));

    ASSERT(Filesystem::Directory::create(gone));
    ASSERT(remove_directory(gone));
    EXPECT_NOT(Filesystem::Directory::list(gone, output));
    ASSERT_EQ(output.get_size(), Count(1));
    EXPECT_EQ(output.get_view().get_data()[0], directory);
    EXPECT(Log::error_contains("stage=open"_view));
    EXPECT(Log::error_contains(gone.get_view().get_native().get_view()));

    const auto unexpected = [&](Filesystem::View::Path, const Filesystem::Entry&) -> Bool {
      ++callbacks;
      return True;
    };

    callbacks = 0;
    EXPECT_NOT(Filesystem::Directory::enumerate(gone, unexpected));
    ASSERT(gone.append("child"_view));
    EXPECT_NOT(Filesystem::Directory::create(gone));

    const auto& ordinary = files.get_view().get_data()[0];
    ASSERT(Filesystem::File::write({}, ordinary));
    EXPECT_NOT(Filesystem::Directory::open_or_create(ordinary));
    EXPECT_NOT(Filesystem::Directory::enumerate(ordinary, unexpected));
    EXPECT_EQ(callbacks, Count(0));
  };

  with_directory(exercise, result);
}

static auto change_directory(Filesystem::View::Path path) -> Bool {
  const auto native = path.get_native().get_view();

#ifdef TOOLCHAIN_WINDOWS

  return SetCurrentDirectoryA(Data::cast<const char>(native.get_data())) != 0;

#else

  return chdir(Data::cast<const char>(native.get_data())) == 0;

#endif
}

VALIDATION_TEST(SystemDirectory, anchors) {
  const auto exercise = [&](const Filesystem::Path<>& temporary) {
    const auto inspect = [&](const Filesystem::Path<>& work) {
      const Bool entered = change_directory(temporary);
      const auto compare = [&](const Filesystem::Path<>& repeated) -> Bool {
        return repeated == work;
      };

      const auto unavailable = [] { return False; };

      const Bool stable = Filesystem::Path<>::decode("[work]:/"_view).visit(compare, unavailable);
      const Bool restored = change_directory(work);
      EXPECT(entered);
      EXPECT(restored);
      EXPECT(stable);
    };

    const auto missing = [&] { EXPECT(False); };

    Filesystem::Path<>::decode("[work]:/"_view).visit(inspect, missing);
  };

  with_directory(exercise, result);

  const auto inspect = [&](const Filesystem::Path<>& path) {
    Count entries = 0;
    const auto stop = [&](Filesystem::View::Path, const Filesystem::Entry&) -> Bool {
      ++entries;
      return False;
    };

    EXPECT(Filesystem::Directory::enumerate(path, stop));
    EXPECT_EQ(entries, Count(1));
  };

  const auto missing = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[root]:/"_view).visit(inspect, missing);
}

#ifdef TOOLCHAIN_LINUX

VALIDATION_TEST(SystemDirectory, links) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto source = directory;
    auto link = source;
    ASSERT(source.append("source.txt"_view));
    ASSERT(link.append("link.txt"_view));
    ASSERT(Filesystem::File::write("target"_view, source));

    const auto native = link.get_view().get_native().get_view();
    if (symlink("source.txt", Data::cast<const char>(native.get_data())) != 0) {
      SKIP("The temporary filesystem cannot create symbolic links."_view);
    }

    const auto inspect_link = [&](const Filesystem::Entry& entry) {
      EXPECT_EQ(entry.get_kind(), Filesystem::Entry::Kind::Link);
    };

    const auto rejected = [&](Filesystem::Entry::Failure) { EXPECT(False); };

    Filesystem::Entry::inspect(link).visit(inspect_link, rejected);

    const auto inspect = [&](const Global::Bytes& bytes) {
      EXPECT_EQ(bytes.get_view(), "target"_view);
    };

    const auto missing = [&] { EXPECT(False); };

    Filesystem::File::read(link).visit(inspect, missing);
    EXPECT(Filesystem::File::remove(link));
    const auto inspect_source = [&](const Filesystem::Entry& entry) {
      EXPECT_EQ(entry.get_kind(), Filesystem::Entry::Kind::File);
    };

    Filesystem::Entry::inspect(source).visit(inspect_source, rejected);

    auto target = directory;
    ASSERT(target.append("target"_view));
    ASSERT(Filesystem::Directory::create(target));
    link = directory;
    ASSERT(link.append("directory-link"_view));

    const auto link_native = link.get_view().get_native().get_view();
    ASSERT_EQ(symlink("target", Data::cast<const char>(link_native.get_data())), 0);

    const auto visit_target = [](Filesystem::View::Path, const Filesystem::Entry&) -> Bool {
      return True;
    };

    EXPECT(Filesystem::Directory::enumerate(link, visit_target));
    EXPECT_NOT(Filesystem::Directory::open_or_create(link));

    auto cycle = directory;
    ASSERT(cycle.append("cycle"_view));
    const auto cycle_native = cycle.get_view().get_native().get_view();
    ASSERT_EQ(symlink("cycle", Data::cast<const char>(cycle_native.get_data())), 0);
    ASSERT(cycle.append("child"_view));

    const auto unexpected = [&](const Filesystem::Entry&) { EXPECT(False); };

    const auto failed = [&](Filesystem::Entry::Failure failure) {
      EXPECT_EQ(failure.reason, Filesystem::Entry::Failure::Reason::HostError);
      EXPECT_EQ(failure.native_code, U32(ELOOP));
    };

    Filesystem::Entry::inspect(cycle).visit(unexpected, failed);
    cycle.detach(1);
    EXPECT(Filesystem::File::remove(cycle));

    Count links = 0;
    const auto observe = [&](Filesystem::View::Path, const Filesystem::Entry& entry) -> Bool {
      if (entry.get_kind() == Filesystem::Entry::Kind::Link) {
        ++links;
      }

      return True;
    };

    EXPECT(Filesystem::Directory::enumerate(directory, observe));
    EXPECT_EQ(links, Count(1));
  };

  with_directory(exercise, result);
}

#endif

#endif
