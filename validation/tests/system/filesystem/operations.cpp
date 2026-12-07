// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include <stdio.h>
#include <string.h>

#include "toolchain/validation/test.hpp"

#include "validation/tests/log.hpp"

#ifdef TOOLCHAIN_WINDOWS
#include <direct.h>

#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/thread/vector.hpp"
#include "perimortem/system/filesystem/directory.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "perimortem/system/filesystem/file.hpp"
#include "perimortem/system/filesystem/path.hpp"
#include "perimortem/system/process/library.hpp"
#include "perimortem/system/random.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

using namespace Toolchain::Validation;
using namespace Perimortem::Tests;

static_assert(__is_constructible(Filesystem::Entry));
static_assert(
    __is_constructible(Filesystem::Entry, Filesystem::Entry::Kind, Count));

#ifndef TOOLCHAIN_WASM

static Harness FilesystemOperations = {
  .name = "System::Filesystem::Operations",
  .setup = Log::begin,
  .teardown = Log::end,
};

VALIDATION_TEST(FilesystemOperations, path_composition_lifetime) {
  char base_components[] = "[work]:/one";
  char relative[] = "two/three.cpp";
  const auto compose = [&](Filesystem::Path& path) -> Bool {
    return path.append(View::Bytes(relative[0], sizeof(relative) - 1));
  };

  const auto invalid_base = []() -> Bool { return False; };
  auto appended = Filesystem::Path::decode(
      View::Bytes(base_components[0], sizeof(base_components) - 1));
  ASSERT(appended);
  ASSERT(appended.visit(compose, invalid_base));
  memset(base_components, '!', sizeof(base_components));
  memset(relative, '!', sizeof(relative));

  const auto check = [&](const Filesystem::Path& path) {
    const auto parent = path.get_parent();
    EXPECT_EQ(path.get_name(), "three.cpp"_view);
    EXPECT_EQ(parent.get_name(), "two"_view);
    EXPECT_EQ(path.get_extension(), "cpp"_view);
  };

  const auto failed = [&] { EXPECT(False); };
  appended.visit(check, failed);

  const auto check_base = [&](Filesystem::Path& base) {
    const auto original = base;
    EXPECT_NOT(base.append("../escape"_view));
    EXPECT_NOT(base.append("/../escape"_view));
    EXPECT_NOT(base.append("two//three"_view));

    const U8 invalid[] = {0xff};
    EXPECT_NOT(base.append(View::Bytes(invalid)));

    EXPECT(base.append({}));
    EXPECT_EQ(base, original);
  };

  Filesystem::Path::decode("[work]:/one"_view).visit(check_base, failed);
}

#endif

#if defined(TOOLCHAIN_LINUX) || defined(TOOLCHAIN_WINDOWS)

static auto retain_child(
    const Filesystem::Path& parent,
    View::Bytes name,
    Thread::Vector<Filesystem::Path>& paths) -> Bool {
  auto child = parent;
  if (!child.append(name)) {
    return False;
  }

  paths.insert(Data::take(child));
  return True;
}

static auto remove_directory(const Filesystem::Path& path) -> Bool {
  const auto native = path.get_native().get_view();

#ifdef TOOLCHAIN_WINDOWS

  return _rmdir(Data::cast<const char>(native.get_data())) == 0;

#else

  return rmdir(Data::cast<const char>(native.get_data())) == 0;

#endif
}

VALIDATION_TEST(FilesystemOperations, native_and_loader) {
  Allocator::Arena arena;
  const auto check = [&](View::Bytes native) {
    EXPECT_NOT(native.is_empty());

#ifdef TOOLCHAIN_WINDOWS

    EXPECT_EQ(native.slice(0, 4), "\\\\?\\"_view);

#else

    EXPECT_EQ(native[0], U8('/'));

#endif
  };

  const auto check_path = [&](const Filesystem::Path& path) {
    check(path.get_native().get_view());
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode("[work]:/"_view).visit(check_path, invalid);

  const auto unexpected = [&](const Process::Library&) { EXPECT(False); };
  const auto missing = [&](const Thread::Bytes& message) {
    EXPECT_NOT(message.is_empty());
  };

  const auto open_missing = [&](const Filesystem::Path& path) {
    Process::Library::open(path).visit(unexpected, missing);
  };

  Filesystem::Path::decode("[work]:/missing-candidate-library"_view)
      .visit(open_missing, invalid);
}

VALIDATION_TEST(FilesystemOperations, directory_and_copy_transactions) {
  Allocator::Arena arena;

  char identifier[80];
  const auto count = snprintf(
      identifier, sizeof(identifier), "filesystem-operations-%016llx",
      Random::generate());
  ASSERT(count > 0 && Count(count) < sizeof(identifier));

  const auto select_root =
      [&](Filesystem::Path& base) -> Storage::Option<Filesystem::Path> {
    if (!Filesystem::Directory::open_or_create(base)) {
      return {};
    }

    if (!base.append(View::Bytes(identifier[0], Count(count)))) {
      return {};
    }

    return Data::take(base);
  };

  const auto invalid_root = []() -> Storage::Option<Filesystem::Path> {
    return {};
  };

  auto selected = Filesystem::Path::decode("[work]:/.bin"_view)
                      .visit(select_root, invalid_root);
  ASSERT(selected);

  const auto exercise = [&](const Filesystem::Path& root) {
    ASSERT(Filesystem::Directory::create(root));
    EXPECT_NOT(Filesystem::Directory::create(root));
    ASSERT(Filesystem::Directory::open_or_create(root));

    Thread::Vector<Filesystem::Path> paths;
    ASSERT(retain_child(root, "source.txt"_view, paths));
    ASSERT(retain_child(root, "destination.txt"_view, paths));
    ASSERT(retain_child(root, "nested"_view, paths));
    ASSERT(retain_child(root, "missing"_view, paths));

    const auto inventory = paths.get_view();
    const auto& source = inventory.get_data()[0];
    const auto& destination = inventory.get_data()[1];
    const auto& nested = inventory.get_data()[2];
    const auto& absent = inventory.get_data()[3];
    ASSERT(Filesystem::File::write("copied bytes"_view, source));
    ASSERT(Filesystem::File::write("old destination"_view, destination));
    ASSERT(Filesystem::Directory::create(nested));

    const auto file = Filesystem::Entry::inspect(source);
    EXPECT_EQ(file.get_kind(), Filesystem::Entry::Kind::File);
    EXPECT_EQ(file.get_size(), "copied bytes"_view.get_size());

    const auto directory_entry = Filesystem::Entry::inspect(nested);
    EXPECT_EQ(directory_entry.get_kind(), Filesystem::Entry::Kind::Directory);

#ifdef TOOLCHAIN_WINDOWS

    EXPECT_EQ(directory_entry.get_size(), Count(0));

#else

    struct stat status;
    const S32 inspected = lstat(
        Data::cast<const char>(nested.get_native().get_view().get_data()),
        &status);
    ASSERT_EQ(inspected, S32(0));
    EXPECT_EQ(directory_entry.get_size(), Count(status.st_size));

#endif

    const auto missing_entry = [&] { EXPECT(False); };

    const auto check_empty_directory =
        [&](const Filesystem::Directory& directory) {
          Count entries = 0;
          const auto unexpected = [&](const Filesystem::Path&,
                                      const Filesystem::Entry&) -> Bool {
            ++entries;
            return True;
          };

          EXPECT(directory.enumerate(unexpected));
          EXPECT_EQ(entries, Count(0));
        };

    Filesystem::Directory::open(nested).visit(
        check_empty_directory, missing_entry);
    EXPECT_NOT(Filesystem::Directory::open_or_create(source));
    ASSERT(Filesystem::File::copy(source, destination));

    const auto check_bytes = [&](View::Bytes bytes) {
      EXPECT_EQ(bytes, "copied bytes"_view);
    };

    const auto missing_bytes = [&] { EXPECT(False); };
    Filesystem::File::read(arena, destination)
        .visit(check_bytes, missing_bytes);
    EXPECT_NOT(Filesystem::File::copy(absent, destination));
    Filesystem::File::read(arena, destination)
        .visit(check_bytes, missing_bytes);
    ASSERT(Filesystem::File::copy(source, source));
    EXPECT_NOT(Filesystem::File::copy(source, nested));
    Filesystem::File::read(arena, source).visit(check_bytes, missing_bytes);

    const auto absent_entry = Filesystem::Entry::inspect(absent);
    EXPECT_EQ(absent_entry.get_kind(), Filesystem::Entry::Kind::Unknown);
    EXPECT_EQ(absent_entry.get_size(), Count(0));

#ifdef TOOLCHAIN_WINDOWS

    auto long_directory = nested;
    Thread::Vector<Filesystem::Path> directories;
    while (long_directory.get_native().get_view().get_size() < 280) {
      ASSERT(long_directory.append("abcdefghijklmnopqrstuvwxyz"_view));
      ASSERT(Filesystem::Directory::create(long_directory));
      directories.insert(long_directory);
    }

    auto long_file = long_directory;
    ASSERT(long_file.append("copied.txt"_view));
    ASSERT(Filesystem::File::copy(source, long_file));
    EXPECT_EQ(
        Filesystem::Entry::inspect(long_file).get_kind(),
        Filesystem::Entry::Kind::File);
    Filesystem::File::read(arena, long_file).visit(check_bytes, missing_bytes);
    EXPECT(Filesystem::File::remove(long_file));
    for (Count index = directories.get_size(); index > 0; --index) {
      EXPECT(remove_directory(directories.get_view().get_data()[index - 1]));
    }

#endif

    auto directory = Filesystem::Directory::open(root);
    ASSERT(directory);

    const auto check_directory = [&](const Filesystem::Directory& directory) {
      EXPECT_EQ(directory.get_path(), root);

      Count counts[3] = {};
      const auto visit_entry = [&](const Filesystem::Path& path,
                                   const Filesystem::Entry& entry) -> Bool {
        if (path.get_name().is_empty()) {
          return False;
        }

        if (entry.get_kind() == Filesystem::Entry::Kind::File) {
          ++counts[0];
          counts[2] += entry.get_size();
        }

        if (entry.get_kind() == Filesystem::Entry::Kind::Directory) {
          ++counts[1];
        }

        return True;
      };

      EXPECT(directory.enumerate(visit_entry));
      EXPECT_EQ(counts[0], Count(2));
      EXPECT_EQ(counts[1], Count(1));
      EXPECT_EQ(counts[2], "copied bytes"_view.get_size() * 2);

      const auto stop = [](const Filesystem::Path&,
                           const Filesystem::Entry&) -> Bool { return False; };

      EXPECT(directory.enumerate(stop));
      EXPECT(directory.enumerate(visit_entry));
      EXPECT_EQ(counts[0], Count(4));
      EXPECT_EQ(counts[1], Count(2));
      EXPECT_EQ(counts[2], "copied bytes"_view.get_size() * 4);
    };

    const auto missing_directory = [&] { EXPECT(False); };
    directory.visit(check_directory, missing_directory);
    ASSERT(Filesystem::File::write({}, source));

    const auto empty_file = Filesystem::Entry::inspect(source);
    EXPECT_EQ(empty_file.get_kind(), Filesystem::Entry::Kind::File);
    EXPECT_EQ(empty_file.get_size(), Count(0));
    ASSERT(Filesystem::File::copy(source, destination));

    const auto check_empty = [&](View::Bytes bytes) {
      EXPECT(bytes.is_empty());
    };

    Filesystem::File::read(arena, destination)
        .visit(check_empty, missing_bytes);
    EXPECT(Filesystem::File::remove(source));
    EXPECT(Filesystem::File::remove(destination));
    EXPECT(remove_directory(nested));
    EXPECT(remove_directory(root));

    const auto check_removed = [&](const Filesystem::Directory& retained) {
      const auto never_called = [](const Filesystem::Path&,
                                   const Filesystem::Entry&) -> Bool {
        return True;
      };

      EXPECT_NOT(retained.enumerate(never_called));
      EXPECT(Log::error_contains(" stage=open "_view));
      EXPECT(Log::error_contains(root.get_native().get_view()));

#ifdef TOOLCHAIN_WINDOWS

      EXPECT(Log::error_contains(" win32="_view));

#else

      EXPECT(Log::error_contains(" errno="_view));

#endif
    };

    directory.visit(check_removed, missing_directory);
  };

  const auto failed = [&] { EXPECT(False); };
  selected.visit(exercise, failed);
}

VALIDATION_TEST(FilesystemOperations, root_directory_visitation) {
  const auto check_root = [&](const Filesystem::Directory& directory) {
    Count entries = 0;
    const auto stop = [&](const Filesystem::Path&,
                          const Filesystem::Entry&) -> Bool {
      ++entries;
      return False;
    };

    EXPECT(directory.enumerate(stop));
    EXPECT_EQ(entries, Count(1));
  };

  const auto missing = [&] { EXPECT(False); };
  const auto open_root = [&](const Filesystem::Path& path) {
    Filesystem::Directory::open(path).visit(check_root, missing);
  };

  Filesystem::Path::decode("[root]:/"_view).visit(open_root, missing);
}

#endif
