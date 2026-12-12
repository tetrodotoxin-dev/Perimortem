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
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/memory/allocator/limits.hpp"
#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/system/filesystem/directory.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "validation/tests/log.hpp"
#include "validation/tests/system/filesystem/file_c.h"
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

static auto expect_contents(
    Storage::Option<View::Bytes> observed,
    View::Bytes expected,
    Test::TestResult& result) -> void {
  const auto inspect = [&](View::Bytes bytes) { EXPECT_EQ(bytes, expected); };

  const auto missing = [&] { EXPECT(False); };

  observed.visit(inspect, missing);
}

static auto expect_entry(
    Filesystem::View::Path path,
    Filesystem::Entry::Kind kind,
    Test::TestResult& result) -> void {
  const auto inspect = [&](const Filesystem::Entry& entry) {
    EXPECT_EQ(entry.get_kind(), kind);
    EXPECT_EQ(entry.get_path(), path);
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
  FILE* stream = fopen(path.get_native(), "rb");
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
    Global::Bytes bytes;
    Managed::Bytes managed_bytes(arena);
    const Container::Resizable<Access::Bytes> output(bytes);
    const Container::Resizable<Access::Bytes> managed_output(managed_bytes);
    auto destination = directory;
    ASSERT(source.append("\xf0\x9f\x90\xa1.bin"_view));
    ASSERT(destination.append("copy.bin"_view));
    ASSERT(Filesystem::File::write(contents, source));
    expect_native(source, contents, result);
    expect_contents(Filesystem::File::read(source, output), contents, result);
    expect_contents(Filesystem::File::read(source, managed_output), contents, result);

    expect_entry(source, Filesystem::Entry::Kind::File, result);

    ASSERT(Filesystem::File::write("previous"_view, destination));
    ASSERT(Filesystem::File::copy(source, destination));
    expect_native(destination, contents, result);
    EXPECT(Filesystem::File::copy(source, source));
    expect_native(source, contents, result);

    ASSERT(Filesystem::File::write({}, source));
    expect_contents(Filesystem::File::read(source, output), {}, result);
    expect_contents(Filesystem::File::read(source, managed_output), {}, result);
    EXPECT(bytes.is_empty());
    EXPECT(managed_bytes.is_empty());
    expect_entry(source, Filesystem::Entry::Kind::File, result);
    ASSERT(Filesystem::File::copy(source, destination));
    expect_native(destination, {}, result);
    EXPECT(Filesystem::File::remove(source));
    EXPECT_NOT(Filesystem::File::remove(source));
    expect_missing(source, result);
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(SystemFile, c_abi) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto source = directory;
    auto destination = directory;
    ASSERT(source.append("source.bin"_view));
    ASSERT(destination.append("copy.bin"_view));

    const auto input = source.get_view().get_view();
    const auto output = destination.get_view().get_view();
    const perimortem_filesystem_view_path source_record(
        perimortem_view_bytes(input.get_data(), input.get_size()));
    const perimortem_filesystem_view_path destination_record(
        perimortem_view_bytes(output.get_data(), output.get_size()));
    const perimortem_view_bytes data(contents.get_data(), contents.get_size());

    ASSERT_EQ(perimortem_validation_file_io(source_record, destination_record, data), U32(0));
    expect_missing(source, result);
    expect_native(destination, contents, result);

    ASSERT(Filesystem::File::append("\n\0"_view, destination));
    expect_native(destination, "{\"value\":42}\0\xff\n\0"_view, result);
    ASSERT(Filesystem::Entry::rename(destination, source));
    expect_missing(destination, result);
    expect_native(source, "{\"value\":42}\0\xff\n\0"_view, result);
  };

  with_directory(exercise, result);
}

VALIDATION_TEST(SystemFile, short_read) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto file = directory;
    ASSERT(file.append("short.bin"_view));
    const Storage::Bytes<8192> contents;
    ASSERT(Filesystem::File::write(contents.get_view(), file));

    class ReadStorage {
     public:
      Filesystem::View::Path file;
      Global::Bytes bytes;
      Bool truncated = False;
    };

    ReadStorage storage(file, Global::Bytes());
    const auto resize = [](void* context, Count size) -> Access::Bytes {
      auto& output = *Data::cast<ReadStorage>(context);
      if (size != 0) {
        output.truncated = Filesystem::File::write({}, output.file);
      }

      output.bytes.forgetful_resize(size);
      return output.bytes.get_access();
    };

    const Container::Resizable<Access::Bytes> output(&storage, resize, resize);
    EXPECT_NOT(Filesystem::File::read(file, output));
    EXPECT(storage.truncated);
    EXPECT(storage.bytes.is_empty());
    EXPECT(Log::warning_contains("reason=eof"_view));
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

    Global::Bytes bytes(contents);
    const Container::Resizable<Access::Bytes> output(bytes);
    EXPECT_NOT(Filesystem::File::read(absent, output));
    EXPECT_EQ(bytes.get_view(), contents);
    EXPECT(Log::warning_contains("read failed. path="_view));
    const auto location = absent.get_view().get_view();
    EXPECT(Log::warning_contains(location.slice(0, location.get_size() - 1)));
    EXPECT(Log::warning_contains("stage=open errno="_view));

    EXPECT_NOT(Filesystem::File::read(directory, output));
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
    while (location.get_view().get_view().get_size() <= 300) {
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
    Managed::Bytes bytes(arena);
    const Container::Resizable<Access::Bytes> file_output(bytes);
    expect_contents(Filesystem::File::read(file, file_output), contents, result);
    expect_entry(file, Filesystem::Entry::Kind::File, result);

    Global::Bytes children;
    const Container::Resizable<Access::Bytes> output(children);
    const auto visit = [&](const Filesystem::Entry& entry) {
      ASSERT_NOT(entry.is_null());
      const auto path = entry.get_path();
      EXPECT_EQ(path, file.get_view());
      EXPECT_EQ(path.get_name(), name.get_view());
      EXPECT(entry.get_next().is_null());
    };

    const auto missing = [&](Filesystem::Directory::Error) { EXPECT(False); };

    Filesystem::Directory::list(location, output).visit(visit, missing);
  };

  with_directory(exercise, result);
}

static auto resize_sparse(Filesystem::View::Path path, Count size) -> Bool {

#ifdef TOOLCHAIN_WINDOWS

  const auto handle = CreateFileA(
      path.get_native(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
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

  return truncate(path.get_native(), S64(size)) == 0;

#endif
}

VALIDATION_TEST(SystemFile, limit) {
  const auto exercise = [&](const Filesystem::Path<>& directory) {
    auto file = directory;
    ASSERT(file.append("large"_view));
    ASSERT(Filesystem::File::write({}, file));
    constexpr Count first_oversize =
        Allocator::largest_block_size - Allocator::Arena::arena_alignment + 1;
    if (!resize_sparse(file, first_oversize)) {
      SKIP("The host cannot create the sparse size-limit fixture."_view);
    }

    Global::Bytes bytes(contents);
    const Container::Resizable<Access::Bytes> output(bytes);
    EXPECT_NOT(Filesystem::File::read(file, output));
    EXPECT_EQ(bytes.get_view(), contents);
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
    const auto location = path.get_view().get_view();
    EXPECT(Log::warning_contains(location.slice(0, location.get_size() - 1)));

    Storage::Bytes<8192> direct;
    EXPECT_NOT(Filesystem::File::write(direct.get_view(), path));
    EXPECT(Log::warning_contains("reason=stream_error errno="_view));
  };

  const auto missing = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[root]:/dev/full"_view).visit(exercise, missing);
}

#endif

#endif
