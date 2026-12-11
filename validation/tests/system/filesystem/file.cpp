// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/file.hpp"

#include <stdio.h>

#include "toolchain/validation/test.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <fileapi.h>
#include <handleapi.h>
#include <ioapiset.h>
#include <winerror.h>

#elifdef TOOLCHAIN_LINUX

#include <errno.h>
#include <unistd.h>

#endif

#include "perimortem/core/data.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/system/filesystem/directory.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "validation/tests/log.hpp"
#include "validation/tests/system/filesystem/temporary.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Tests;
using namespace Toolchain::Validation;

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

static Harness SystemFile = {
  .name = "System::Filesystem::File",
  .setup = Log::begin,
  .teardown = Log::end,
};

static constexpr auto contents = "{\"value\":42}\0\xff"_view;

template <typename value_type>
static auto expect_contents(
    Storage::Option<value_type>&& observed,
    View::Bytes expected,
    Test::TestResult& result) -> void {
  const auto inspect = [&](View::Bytes bytes) { EXPECT_EQ(bytes, expected); };

  const auto missing = [&] { EXPECT(False); };

  observed.visit(inspect, missing);
}

static auto expect_entry(
    Filesystem::View::Path path,
    Filesystem::Entry::Kind kind,
    Count size,
    Test::TestResult& result) -> void {
  const auto inspect = [&](const Filesystem::Entry& entry) {
    EXPECT_EQ(entry.get_kind(), kind);
    EXPECT_EQ(entry.get_size(), size);
  };

  const auto failed = [&](Filesystem::Entry::Failure) { EXPECT(False); };

  Filesystem::Entry::inspect(path).visit(inspect, failed);
}

static auto expect_missing(Filesystem::View::Path path, Test::TestResult& result) -> void {
  const auto inspect = [&](const Filesystem::Entry&) { EXPECT(False); };

  const auto failed = [&](Filesystem::Entry::Failure failure) {
    EXPECT_EQ(failure.reason, Filesystem::Entry::Failure::Reason::Missing);

#ifdef TOOLCHAIN_WINDOWS

    EXPECT_EQ(failure.native_code, U32(ERROR_FILE_NOT_FOUND));

#else

    EXPECT_EQ(failure.native_code, U32(ENOENT));

#endif
  };

  Filesystem::Entry::inspect(path).visit(inspect, failed);
}

// Native stdio checks File::write without relying on File::read.
static auto expect_native(
    Filesystem::View::Path path,
    View::Bytes expected,
    Test::TestResult& result) -> void {
  const auto native = path.get_native().get_view();
  FILE* stream = fopen(Data::cast<const char>(native.get_data()), "rb");
  ASSERT(stream);

  U8 buffer[64];
  const CppSize size = fread(buffer, 1, sizeof(buffer), stream);
  const S32 error = ferror(stream);
  const S32 closed = fclose(stream);
  EXPECT_EQ(error, S32(0));
  EXPECT_EQ(closed, S32(0));
  EXPECT_EQ(View::Bytes(buffer[0], Count(size)), expected);
}

VALIDATION_TEST(SystemFile, lifecycle) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    Allocator::Arena arena;
    Filesystem::Path<Managed::Bytes> source(directory, arena);
    auto destination = directory;
    ASSERT(source.append("\xf0\x9f\x90\xa1.bin"_view));
    ASSERT(destination.append("copy.bin"_view));
    ASSERT(Filesystem::File::write(contents, source));
    expect_native(source, contents, result);
    expect_contents(Filesystem::File::read(source), contents, result);

    expect_contents(Filesystem::File::read(arena, source), contents, result);

    expect_entry(source, Filesystem::Entry::Kind::File, contents.get_size(), result);

    ASSERT(Filesystem::File::write("previous"_view, destination));
    ASSERT(Filesystem::File::copy(source, destination));
    expect_native(destination, contents, result);
    EXPECT(Filesystem::File::copy(source, source));
    expect_native(source, contents, result);

    ASSERT(Filesystem::File::write({}, source));
    expect_contents(Filesystem::File::read(source), {}, result);
    expect_contents(Filesystem::File::read(arena, source), {}, result);
    expect_entry(source, Filesystem::Entry::Kind::File, 0, result);
    ASSERT(Filesystem::File::copy(source, destination));
    expect_native(destination, {}, result);
    EXPECT(Filesystem::File::remove(source));
    EXPECT_NOT(Filesystem::File::remove(source));
    expect_missing(source, result);
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(SystemFile, failures) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto absent = directory;
    auto destination = absent;
    ASSERT(absent.append("missing"_view));
    ASSERT(destination.append("preserved.txt"_view));
    ASSERT(Filesystem::File::write(contents, destination));

    EXPECT_NOT(Filesystem::File::read(absent));
    EXPECT(Log::warning_contains("read failed. path="_view));
    EXPECT(Log::warning_contains(absent.get_view().get_native().get_view()));
    EXPECT(Log::warning_contains("stage=open errno="_view));

    Allocator::Arena arena;
    EXPECT_NOT(Filesystem::File::read(arena, absent));
    EXPECT_NOT(Filesystem::File::read(directory));
    EXPECT_NOT(Filesystem::File::write(contents, directory));
    EXPECT_NOT(Filesystem::File::copy(absent, destination));
    expect_native(destination, contents, result);
    EXPECT_NOT(Filesystem::File::copy(destination, directory));
    expect_native(destination, contents, result);

    auto nested = absent;
    ASSERT(nested.append("child.txt"_view));
    EXPECT_NOT(Filesystem::File::write(contents, nested));
    expect_missing(absent, result);
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(SystemFile, long_paths) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto location = directory;
    while (location.get_view().get_native().get_view().get_size() < 300) {
      ASSERT(location.append("abcdefghijklmnopqrstuvwxyz"_view));
      ASSERT(Filesystem::Directory::create(location));
    }

    Global::Bytes name;

#ifdef TOOLCHAIN_WINDOWS

    const Count characters = 100;

#else

    // Linux commonly limits each filename to 255 bytes, rather than UTF-16.
    const Count characters = 80;

#endif

    for (Count index = 0; index < characters; ++index) {
      name.concat("\xe7\x95\x8c"_view);
    }

    name.concat(".txt"_view);

    auto file = location;
    ASSERT(file.append(name.get_view()));
    ASSERT(Filesystem::File::write(contents, file));
    expect_native(file, contents, result);

    Allocator::Arena arena;
    expect_contents(Filesystem::File::read(arena, file), contents, result);
    expect_entry(file, Filesystem::Entry::Kind::File, contents.get_size(), result);

    Count seen = 0;
    Bool matches = True;
    const auto visit = [&](Filesystem::View::Path path, const Filesystem::Entry&) -> Bool {
      const Bool same_path = path == file.get_view();
      const Bool same_name = path.get_name() == name.get_view();
      matches = matches && same_path && same_name;
      ++seen;
      return True;
    };

    EXPECT(Filesystem::Directory::enumerate(location, visit));
    EXPECT(matches);
    EXPECT_EQ(seen, Count(1));
  };

  with_directory(exercise, result);
}

static auto resize_sparse(Filesystem::View::Path path, Count size) -> Bool {
  const auto native = path.get_native().get_view();

#ifdef TOOLCHAIN_WINDOWS

  const auto handle = CreateFileA(
      Data::cast<const char>(native.get_data()), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
      FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE) {
    return False;
  }

  // FSCTL_SET_SPARSE lets this test extend the file without reserving disk space for its contents.
  U8 enabled = 1;
  DWORD returned = 0;
  const Bool sparse =
      DeviceIoControl(handle, 0x900c4, &enabled, sizeof(enabled), nullptr, 0, &returned, nullptr);
  Bool resized = False;
  if (sparse) {
    LARGE_INTEGER offset;
    offset.QuadPart = S64(size);

    // Zero selects FILE_BEGIN without importing winbase.h for that constant.

    const Bool positioned = SetFilePointerEx(handle, offset, nullptr, 0);
    if (positioned) {
      resized = SetEndOfFile(handle);
    }
  }

  const Bool closed = CloseHandle(handle);
  return resized && closed;

#else

  return truncate(Data::cast<const char>(native.get_data()), S64(size)) == 0;

#endif
}

VALIDATION_TEST(SystemFile, limit) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto file = directory;
    ASSERT(file.append("large"_view));
    ASSERT(Filesystem::File::write({}, file));
    constexpr Count first_oversize = (Count(1) << 35) + 1;
    if (!resize_sparse(file, first_oversize)) {
      SKIP("The host cannot create the sparse size-limit fixture."_view);
    }

    EXPECT_NOT(Filesystem::File::read(file));
    EXPECT(Log::warning_contains("stage=size value=34359738369 limit=34359738368"_view));
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(SystemFile, arena_limit) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto file = directory;
    ASSERT(file.append("large"_view));
    ASSERT(Filesystem::File::write({}, file));
    constexpr Count block_size = Count(1) << 35;
    constexpr Count first_oversize = block_size - Allocator::Arena::arena_alignment + 1;
    if (!resize_sparse(file, first_oversize)) {
      SKIP("The host cannot create the sparse size-limit fixture."_view);
    }

    Allocator::Arena arena;
    EXPECT_NOT(Filesystem::File::read(arena, file));
    EXPECT(Log::warning_contains("stage=size value=34359738361 limit=34359738360"_view));
  };

  with_directory(exercise, result);
}

#ifdef TOOLCHAIN_LINUX

VALIDATION_TEST(SystemFile, full) {
  const auto exercise = [&](const Filesystem::Path<>& path) {
    const auto available = [](const Filesystem::Entry&) { return True; };

    const auto unavailable = [](Filesystem::Entry::Failure) { return False; };

    if (!Filesystem::Entry::inspect(path).visit(available, unavailable)) {
      SKIP("The host does not provide /dev/full."_view);
    }

    EXPECT_NOT(Filesystem::File::write(contents, path));
    EXPECT(Log::warning_contains("stage=close errno="_view));
    EXPECT(Log::warning_contains(path.get_view().get_native().get_view()));

    Storage::Bytes<8192> direct;
    EXPECT_NOT(Filesystem::File::write(direct.get_view(), path));
    EXPECT(Log::warning_contains("reason=stream_error errno="_view));
  };

  const auto missing = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[root]:/dev/full"_view).visit(exercise, missing);
}

#endif

#endif
