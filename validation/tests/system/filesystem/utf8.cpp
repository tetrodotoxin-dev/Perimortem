// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include <stdio.h>

#include "toolchain/validation/test.hpp"

#ifdef TOOLCHAIN_WINDOWS
#include <direct.h>
#elifdef TOOLCHAIN_LINUX
#include <unistd.h>
#endif

#include "perimortem/core/data.hpp"
#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/memory/global/set.hpp"
#include "perimortem/memory/global/vector.hpp"
#include "perimortem/memory/thread/vector.hpp"
#include "perimortem/system/filesystem/directory.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "perimortem/system/filesystem/file.hpp"
#include "perimortem/system/random.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Toolchain::Validation;

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

static Harness Utf8Filesystem = {.name = "System::Filesystem::Utf8"};

template <typename callback_type>
static auto with_directory(callback_type callback, Test::TestResult& result)
    -> void {
  const auto missing = [&] { EXPECT(False); };
  const auto in_temp = [&](Filesystem::Path& root) {
    char suffix[80];
    const S32 length = snprintf(
        suffix, sizeof(suffix), "tetro-\xe7\x95\x8c-%016llx",
        Random::generate());
    ASSERT(length > 0);
    ASSERT(Count(length) < sizeof(suffix));
    ASSERT(root.append(View::Bytes(suffix[0], Count(length))));
    Filesystem::Directory::create(root).visit(callback, missing);

    const char* native =
        Data::cast<const char>(root.get_native().get_view().get_data());

#ifdef TOOLCHAIN_WINDOWS

    EXPECT_EQ(_rmdir(native), 0);

#elifdef TOOLCHAIN_LINUX

    EXPECT_EQ(rmdir(native), 0);

#endif
  };

  Filesystem::Path::decode("[temp]:/"_view).visit(in_temp, missing);
}

static auto check_name(View::Bytes name, Test::TestResult& result) -> void {
  const auto missing = [&] { EXPECT(False); };
  const auto use_directory = [&](const Filesystem::Directory& directory) {
    EXPECT(Filesystem::Directory::open(directory.get_path()));

    auto file = directory.get_path();
    ASSERT(file.append(name));
    ASSERT(Filesystem::File::write("contents"_view, file));

    const auto entry = Filesystem::Entry::inspect(file);
    EXPECT_EQ(entry.get_kind(), Filesystem::Entry::Kind::File);
    EXPECT_EQ(entry.get_size(), Count(8));

    const auto check_content = [&](const Global::Bytes& content) {
      EXPECT_EQ(content.get_view(), "contents"_view);
    };

    Filesystem::File::read(file).visit(check_content, missing);

    Bool found = False;
    const auto observe_name = [&](const Filesystem::Path& path,
                                  const Filesystem::Entry& entry) -> Bool {
      if (path.get_name() == name) {
        found = entry.get_kind() == Filesystem::Entry::Kind::File;
      }

      return True;
    };

    EXPECT(directory.enumerate(observe_name));
    EXPECT(found);
    EXPECT(Filesystem::File::remove(file));
  };

  with_directory(use_directory, result);
}

VALIDATION_TEST(Utf8Filesystem, unicode) {
  check_name("\xe7\x95\x8c.txt"_view, result);
}

VALIDATION_TEST(Utf8Filesystem, long_name) {
  Global::Bytes name;
  for (Count index = 0; index < 100; ++index) {
    name.concat("\xe7\x95\x8c"_view);
  }

  name.concat(".txt"_view);
  check_name(name.get_view(), result);
}

VALIDATION_TEST(Utf8Filesystem, batch) {
  const auto exercise = [&](const Filesystem::Directory& directory) {
    Thread::Vector<Filesystem::Path> files;
    for (U32 index = 0; index < 300; ++index) {
      char name[32];
      const S32 length = snprintf(name, sizeof(name), "item-%u.txt", index);
      ASSERT(length > 0);
      ASSERT(Count(length) < sizeof(name));

      auto file = directory.get_path();
      ASSERT(file.append(View::Bytes(name[0], Count(length))));
      ASSERT(Filesystem::File::write({}, file));
      files.insert(Data::take(file));
    }

    Global::Set<Global::Bytes> names;
    const auto collect_name = [&](const Filesystem::Path& path,
                                  const Filesystem::Entry& entry) -> Bool {
      if (entry.get_kind() != Filesystem::Entry::Kind::File) {
        return False;
      }

      return names.insert(Global::Bytes(path.get_name()));
    };

    EXPECT(directory.enumerate(collect_name));
    EXPECT_EQ(names.get_size(), files.get_size());
    for (Count index = 0; index < files.get_size(); ++index) {
      const auto& file = files.get_view().get_data()[index];
      EXPECT(names.contains(Global::Bytes(file.get_name())));
      EXPECT(Filesystem::File::remove(file));
    }
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(Utf8Filesystem, recursive) {
  const auto exercise = [&](const Filesystem::Directory& root) {
    const View::Bytes names[] = {"one"_view, "two"_view, "three"_view};
    Thread::Vector<Filesystem::Path> paths;
    for (const auto name : names) {
      auto directory = root.get_path();
      ASSERT(directory.append(name));
      ASSERT(Filesystem::Directory::create(directory));

      auto file = directory;
      ASSERT(file.append("🐡.txt"_view));
      ASSERT(Filesystem::File::write({}, file));
      paths.insert(Data::take(directory));
    }

    Count directories = 0;
    Count files = 0;
    const auto missing = [&] { EXPECT(False); };
    const auto inspect_path = [&](const Filesystem::Path& path,
                                  const Filesystem::Entry& entry) {
      const auto retained = path;
      const auto kind = entry.get_kind();
      EXPECT_EQ(kind, Filesystem::Entry::Kind::Directory);
      ++directories;

      const auto scan = [&](const Filesystem::Directory& directory) {
        const auto inspect_file = [&](const Filesystem::Path& file,
                                      const Filesystem::Entry& observed) {
          EXPECT_EQ(file.get_name(), "🐡.txt"_view);
          EXPECT_EQ(observed.get_kind(), Filesystem::Entry::Kind::File);
          ++files;
        };

        const auto child = [&](const Filesystem::Path& file,
                               const Filesystem::Entry& observed) -> Bool {
          inspect_file(file, observed);
          return True;
        };

        EXPECT(directory.enumerate(child));
      };

      Filesystem::Directory::open(path).visit(scan, missing);
      EXPECT_EQ(path, retained);
      EXPECT_EQ(entry.get_kind(), kind);
    };

    const auto inspect = [&](const Filesystem::Path& path,
                             const Filesystem::Entry& entry) -> Bool {
      inspect_path(path, entry);
      return True;
    };

    EXPECT(root.enumerate(inspect));
    EXPECT_EQ(directories, Count(3));
    EXPECT_EQ(files, Count(3));
    for (Count index = 0; index < paths.get_size(); ++index) {
      const auto& directory = paths.get_view().get_data()[index];
      auto file = directory;
      ASSERT(file.append("🐡.txt"_view));
      EXPECT(Filesystem::File::remove(file));

      const char* native =
          Data::cast<const char>(directory.get_native().get_view().get_data());

#ifdef TOOLCHAIN_WINDOWS

      EXPECT_EQ(_rmdir(native), 0);

#else

      EXPECT_EQ(rmdir(native), 0);

#endif
    }
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(Utf8Filesystem, removed_entries) {
  const auto exercise = [&](const Filesystem::Directory& directory) {
    Thread::Vector<Filesystem::Path> files;
    for (U32 index = 0; index < 24; ++index) {
      char name[32];
      const S32 length = snprintf(name, sizeof(name), "removed-%u", index);
      ASSERT(length > 0);
      ASSERT(Count(length) < sizeof(name));

      auto file = directory.get_path();
      ASSERT(file.append(View::Bytes(name[0], Count(length))));
      ASSERT(Filesystem::File::write({}, file));
      files.insert(Data::take(file));
    }

    Count callbacks = 0;
    Bool removed = True;
    const auto remove = [&](const Filesystem::Path&,
                            const Filesystem::Entry&) -> Bool {
      const Bool first = callbacks == 0;
      ++callbacks;
      if (first) {
        for (Count index = 0; index < files.get_size(); ++index) {
          const auto& file = files.get_view().get_data()[index];
          const Bool applied = Filesystem::File::remove(file);
          removed = applied && removed;
        }
      }

      return True;
    };

    EXPECT(directory.enumerate(remove));
    EXPECT(removed);
    EXPECT(callbacks >= 1);
    EXPECT(callbacks <= files.get_size());

    Count remaining = 0;
    const auto observe = [&](const Filesystem::Path&,
                             const Filesystem::Entry&) -> Bool {
      ++remaining;
      return True;
    };

    EXPECT(directory.enumerate(observe));
    EXPECT_EQ(remaining, Count(0));
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(Utf8Filesystem, list) {
  Thread::Vector<Filesystem::Path> retained;
  const auto exercise = [&](const Filesystem::Directory& directory) {
    EXPECT(directory.list(retained));
    EXPECT(retained.is_empty());

    auto file = directory.get_path();
    ASSERT(file.append("🐡.txt"_view));
    ASSERT(Filesystem::File::write("contents"_view, file));

    auto nested = directory.get_path();
    ASSERT(nested.append("nested"_view));
    ASSERT(Filesystem::Directory::create(nested));

    retained.insert(directory.get_path());
    ASSERT(directory.list(retained));
    ASSERT_EQ(retained.get_size(), Count(3));
    EXPECT_EQ(retained.get_view().get_data()[0], directory.get_path());

    Bool found_file = False;
    Bool found_directory = False;
    for (Count index = 1; index < retained.get_size(); ++index) {
      const auto& path = retained.get_view().get_data()[index];
      if (path == file) {
        found_file = True;
      }

      if (path == nested) {
        found_directory = True;
      }
    }

    EXPECT(found_file);
    EXPECT(found_directory);

    Global::Vector<Filesystem::Path> global;
    EXPECT(directory.list(global));
    EXPECT_EQ(global.get_size(), Count(2));
    EXPECT(Filesystem::File::remove(file));

    const char* native =
        Data::cast<const char>(nested.get_native().get_view().get_data());

#ifdef TOOLCHAIN_WINDOWS

    EXPECT_EQ(_rmdir(native), 0);

#else

    EXPECT_EQ(rmdir(native), 0);

#endif
  };

  with_directory(exercise, result);
  ASSERT_EQ(retained.get_size(), Count(3));
  for (Count index = 1; index < retained.get_size(); ++index) {
    const auto& path = retained.get_view().get_data()[index];
    EXPECT_NOT(path.get_name().is_empty());
    EXPECT_EQ(path.get_parent(), retained.get_view().get_data()[0]);
  }
}

VALIDATION_TEST(Utf8Filesystem, list_failure) {
  const auto exercise = [&](const Filesystem::Directory& directory) {
    auto gone = directory.get_path();
    ASSERT(gone.append("gone"_view));

    const auto inspect = [&](const Filesystem::Directory& child) {
      Thread::Vector<Filesystem::Path> output;
      output.insert(directory.get_path());

      const char* native =
          Data::cast<const char>(gone.get_native().get_view().get_data());

#ifdef TOOLCHAIN_WINDOWS

      ASSERT_EQ(_rmdir(native), 0);

#else

      ASSERT_EQ(rmdir(native), 0);

#endif

      EXPECT_NOT(child.list(output));
      ASSERT_EQ(output.get_size(), Count(1));
      EXPECT_EQ(output.get_view().get_data()[0], directory.get_path());
    };

    const auto missing = [&] { EXPECT(False); };
    Filesystem::Directory::create(gone).visit(inspect, missing);
  };

  with_directory(exercise, result);
}

#endif
