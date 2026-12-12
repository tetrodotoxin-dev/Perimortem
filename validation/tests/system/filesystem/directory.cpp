// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/directory.hpp"

#include <stdio.h>

#include "toolchain/validation/test.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <processenv.h>
#include <winerror.h>

#elifdef TOOLCHAIN_LINUX

#include <errno.h>
#include <unistd.h>

#endif

#include "perimortem/memory/global/set.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/system/filesystem/file.hpp"
#include "validation/tests/log.hpp"
#include "validation/tests/system/filesystem/directory_c.h"
#include "validation/tests/system/filesystem/temporary.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Tests;
using namespace Toolchain::Validation;

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

static_assert(Filesystem::Entry().get_next().get_next().is_null());

static Harness SystemDirectory = {
  .name = "System::Filesystem::Directory",
  .setup = Log::begin,
  .teardown = Log::end,
};

VALIDATION_TEST(SystemDirectory, tree) {
  Allocator::Arena arena;
  Managed::Bytes retained(arena);
  const Container::Resizable<Access::Bytes> output(retained);

  const auto exercise = [&](const Filesystem::Path<>& directory) {
    const auto missing = [&](Filesystem::Directory::Error) { EXPECT(False); };

    const auto empty = [&](const Filesystem::Entry& entry) { EXPECT(entry.is_null()); };

    EXPECT_NOT(Filesystem::Directory::create(directory));
    EXPECT(Filesystem::Directory::open_or_create(directory));
    Filesystem::Directory::list(directory, output).visit(empty, missing);
    EXPECT(retained.is_empty());

    // The scan must keep its place when the host fills one query buffer and supplies more records
    // in the next read.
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

    const auto inspect_root = [&](const Filesystem::Entry& entry) {
      EXPECT_EQ(entry.get_kind(), Filesystem::Entry::Kind::Directory);
      EXPECT_EQ(entry.get_path(), directory.get_view());
    };

    const auto rejected = [&](Filesystem::Entry::Failure) { EXPECT(False); };

    Filesystem::Entry::inspect(directory).visit(inspect_root, rejected);

    Global::Set<Global::Bytes> observed;
    Count branches = 0;
    Count leaves = 0;
    const auto leaf = [&](const Filesystem::Entry& entry) {
      ASSERT_NOT(entry.is_null());
      EXPECT_EQ(entry.get_path().get_name(), "\xf0\x9f\x90\xa1.txt"_view);
      EXPECT_EQ(entry.get_kind(), Filesystem::Entry::Kind::File);
      EXPECT(entry.get_next().is_null());
      ++leaves;
    };

    const auto inspect = [&](const Filesystem::Entry& first) {
      ASSERT_NOT(first.is_null());
      for (auto entry = first; !entry.is_null(); entry = entry.get_next()) {
        const auto path = entry.get_path();
        EXPECT(observed.insert(Global::Bytes(path.get_name())));

        auto parent = Filesystem::Path<>(path);
        parent.detach(1);
        EXPECT_EQ(parent, directory);
        if (entry.get_kind() == Filesystem::Entry::Kind::File) {
          continue;
        }

        ASSERT_EQ(entry.get_kind(), Filesystem::Entry::Kind::Directory);
        ++branches;

        Global::Bytes children;
        const Container::Resizable<Access::Bytes> nested(children);
        const auto before = path.get_name();

        Filesystem::Directory::list(path, nested).visit(leaf, missing);
        EXPECT_EQ(entry.get_path().get_name(), before);
      }
    };

    Filesystem::Directory::list(directory, output).visit(inspect, missing);
    EXPECT_EQ(observed.get_size(), file_count + 3);
    EXPECT_EQ(branches, Count(3));
    EXPECT_EQ(leaves, Count(3));
    for (Count index = 0; index < file_count; ++index) {
      char name[32];
      const S32 size = snprintf(name, sizeof(name), "item-%llu.txt", index);
      ASSERT(size > 0);
      EXPECT(observed.contains(Global::Bytes(View::Bytes(name[0], Count(size)))));
    }
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(SystemDirectory, rename) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto source = directory;
    auto destination = directory;
    ASSERT(source.append("source"_view));
    ASSERT(destination.append("destination"_view));
    ASSERT(Filesystem::Directory::create(source));
    ASSERT(Filesystem::Directory::create(destination));
    auto child = source;
    ASSERT(child.append("child"_view));
    ASSERT(Filesystem::File::write("content"_view, child));

    const auto source_native = source.get_view().get_view();
    const auto destination_native = destination.get_view().get_view();
    const perimortem_filesystem_view_path source_record(
        perimortem_view_bytes(source_native.get_data(), source_native.get_size()));
    const perimortem_filesystem_view_path destination_record(
        perimortem_view_bytes(destination_native.get_data(), destination_native.get_size()));
    ASSERT_EQ(perimortem_validation_directory_rename(source_record, destination_record), U32(0));

    auto moved_child = destination;
    Global::Bytes contents;
    const Container::Resizable<Access::Bytes> output(contents);
    ASSERT(moved_child.append("child"_view));
    ASSERT(Filesystem::File::read(moved_child, output));
    EXPECT_EQ(contents.get_view(), "content"_view);
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(SystemDirectory, list_abi) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    Global::Bytes bytes;
    const Container::Resizable<Access::Bytes> output(bytes);
    const auto empty = [&](const Filesystem::Entry& entry) {
      EXPECT(entry.is_null());
      EXPECT(entry.get_next().get_next().is_null());
    };

    const auto failed = [&](Filesystem::Directory::Error) { EXPECT(False); };

    Filesystem::Directory::list(directory, output).visit(empty, failed);
    EXPECT(bytes.is_empty());

    const auto native = directory.get_view().get_view();
    const perimortem_filesystem_view_path record(
        perimortem_view_bytes(native.get_data(), native.get_size()));
    EXPECT_EQ(perimortem_validation_directory_null(record), U32(0));

    auto first = directory;
    auto second = directory;
    auto file = directory;
    ASSERT(first.append("first"_view));
    ASSERT(second.append("second"_view));
    ASSERT(file.append("\xf0\x9f\x90\xa1.txt"_view));
    ASSERT(Filesystem::Directory::create(first));
    ASSERT(Filesystem::Directory::create(second));
    ASSERT(Filesystem::File::write("data"_view, file));

    EXPECT_EQ(perimortem_validation_directory_list(record), U32(0));

    const auto inspect = [&](const Filesystem::Entry& observed) {
      EXPECT_EQ(observed.get_path(), file.get_view());
      EXPECT(observed.get_next().is_null());
    };

    const auto rejected = [&](Filesystem::Entry::Failure) { EXPECT(False); };

    Filesystem::Entry::inspect(file).visit(inspect, rejected);

    auto missing = directory;
    ASSERT(missing.append("missing"_view));

    const auto file_native = file.get_view().get_view();
    const auto missing_native = missing.get_view().get_view();
    const perimortem_filesystem_view_path file_record(
        perimortem_view_bytes(file_native.get_data(), file_native.get_size()));
    const perimortem_filesystem_view_path missing_record(
        perimortem_view_bytes(missing_native.get_data(), missing_native.get_size()));

#ifdef TOOLCHAIN_WINDOWS

    const U32 missing_code = ERROR_FILE_NOT_FOUND;

#else

    const U32 missing_code = ENOENT;

#endif

    EXPECT_EQ(
        perimortem_validation_entry_inspect(file_record, missing_record, missing_code), U32(0));
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(SystemDirectory, changes) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    for (U32 index = 0; index < 16; ++index) {
      char name[32];
      const S32 size = snprintf(name, sizeof(name), "removed-%u", index);
      ASSERT(size > 0);

      auto file = directory;
      ASSERT(file.append(View::Bytes(name[0], Count(size))));
      ASSERT(Filesystem::File::write({}, file));
    }

    Global::Bytes bytes;
    const Container::Resizable<Access::Bytes> output(bytes);
    Count removed = 0;
    const auto remove = [&](const Filesystem::Entry& first) {
      ASSERT_NOT(first.is_null());
      for (auto entry = first; !entry.is_null(); entry = entry.get_next()) {
        EXPECT(Filesystem::File::remove(entry.get_path()));
        ++removed;
      }
    };

    const auto failed = [&](Filesystem::Directory::Error) { EXPECT(False); };

    Filesystem::Directory::list(directory, output).visit(remove, failed);
    EXPECT_EQ(removed, Count(16));

    const auto empty = [&](const Filesystem::Entry& entry) { EXPECT(entry.is_null()); };

    Filesystem::Directory::list(directory, output).visit(empty, failed);
    EXPECT(bytes.is_empty());

    auto gone = directory;
    ASSERT(gone.append("gone"_view));

    ASSERT(Filesystem::Directory::create(gone));
    ASSERT(Filesystem::Directory::remove(gone));
    bytes.resize(8);

    const auto unexpected = [&](const Filesystem::Entry&) { EXPECT(False); };

    const auto host_error = [&](Filesystem::Directory::Error error) {
      EXPECT_EQ(error, Filesystem::Directory::Error::HostError);
    };

    Filesystem::Directory::list(gone, output).visit(unexpected, host_error);
    EXPECT(bytes.is_empty());
    EXPECT(Log::error_contains("stage=open"_view));
    const auto location = gone.get_view().get_view();
    EXPECT(Log::error_contains(location.slice(0, location.get_size() - 1)));

    ASSERT(gone.append("child"_view));
    EXPECT_NOT(Filesystem::Directory::create(gone));

    auto ordinary = directory;
    ASSERT(ordinary.append("ordinary"_view));
    ASSERT(Filesystem::File::write({}, ordinary));
    EXPECT_NOT(Filesystem::Directory::open_or_create(ordinary));
    Filesystem::Directory::list(ordinary, output).visit(unexpected, host_error);
  };

  with_directory(exercise, result);
}

static auto change_directory(Filesystem::View::Path path) -> Bool {

#ifdef TOOLCHAIN_WINDOWS

  return SetCurrentDirectoryA(path.get_native()) != 0;

#else

  return chdir(path.get_native()) == 0;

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
}

#ifdef TOOLCHAIN_LINUX

VALIDATION_TEST(SystemDirectory, links) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto source = directory;
    auto link = source;
    ASSERT(source.append("source.txt"_view));
    ASSERT(link.append("link.txt"_view));
    ASSERT(Filesystem::File::write("target"_view, source));

    if (symlink("source.txt", link.get_view().get_native()) != 0) {
      SKIP("The temporary filesystem cannot create symbolic links."_view);
    }

    const auto inspect_link = [&](const Filesystem::Entry& entry) {
      EXPECT_EQ(entry.get_kind(), Filesystem::Entry::Kind::Link);
    };

    const auto rejected = [&](Filesystem::Entry::Failure) { EXPECT(False); };

    Filesystem::Entry::inspect(link).visit(inspect_link, rejected);

    Global::Bytes bytes;
    const Container::Resizable<Access::Bytes> file_output(bytes);
    EXPECT(Filesystem::File::read(link, file_output));
    EXPECT_EQ(bytes.get_view(), "target"_view);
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

    ASSERT_EQ(symlink("target", link.get_view().get_native()), 0);

    Global::Bytes children;
    const Container::Resizable<Access::Bytes> output(children);
    const auto visit_target = [&](const Filesystem::Entry& entry) { EXPECT(entry.is_null()); };

    const auto list_failed = [&](Filesystem::Directory::Error) { EXPECT(False); };

    Filesystem::Directory::list(link, output).visit(visit_target, list_failed);
    EXPECT_NOT(Filesystem::Directory::open_or_create(link));

    auto cycle = directory;
    ASSERT(cycle.append("cycle"_view));
    ASSERT_EQ(symlink("cycle", cycle.get_view().get_native()), 0);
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
    const auto observe = [&](const Filesystem::Entry& first) {
      ASSERT_NOT(first.is_null());
      for (auto entry = first; !entry.is_null(); entry = entry.get_next()) {
        if (entry.get_kind() == Filesystem::Entry::Kind::Link) {
          ++links;
        }
      }
    };

    Filesystem::Directory::list(directory, output).visit(observe, list_failed);
    EXPECT_EQ(links, Count(1));
  };

  with_directory(exercise, result);
}

#endif

#endif
