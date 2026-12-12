// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/library.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "perimortem/system/filesystem/path.hpp"
#include "validation/tests/log.hpp"
#include "validation/tests/system/process/library_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Tests;
using namespace Toolchain::Validation;

#ifdef TOOLCHAIN_WINDOWS

static constexpr auto host_library = "[root]:/Windows/System32/version.dll"_view;
static constexpr View::Bytes host_symbol = "GetFileVersionInfoSizeW"_view;

#elifdef TOOLCHAIN_LINUX

static constexpr auto host_library = "[root]:/lib/x86_64-linux-gnu/libc.so.6"_view;
static constexpr View::Bytes host_symbol = "malloc"_view;

#endif

static Harness SystemProcessLibrary = {
  .name = "System::Process::Library",
  .setup = Log::begin,
  .teardown = Log::end,
};

#ifndef TOOLCHAIN_WASM

VALIDATION_TEST(SystemProcessLibrary, missing_library) {
  const auto unexpected = [&](Process::Library& library) {
    EXPECT(library.close());
    EXPECT(False);
  };

  const auto failed = [&](const Thread::Bytes& error) { EXPECT_NOT(error.is_empty()); };

  const auto open = [&](const Filesystem::Path<>& path) {
    Process::Library::open(path).visit(unexpected, failed);

    const auto native = path.get_view().get_view();
    const perimortem_filesystem_view_path record(
        perimortem_view_bytes(native.get_data(), native.get_size()));
    EXPECT_EQ(perimortem_validation_library_missing(record), U32(0));
  };

  const auto invalid = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[work]:/perimortem_validation_missing_library"_view)
      .visit(open, invalid);
  EXPECT_EQ(Log::captured_count(), Count(0));
}

#endif

VALIDATION_TEST(SystemProcessLibrary, close) {

#if defined(TOOLCHAIN_LINUX) || defined(TOOLCHAIN_WINDOWS)

  const auto found = [&](void* address) { EXPECT(address); };

  const auto unexpected = [&](void*) { EXPECT(False); };

  const auto closed = [&](const Thread::Bytes& error) {
    EXPECT_EQ(error.get_view(), "Library has no module handle."_view);
  };

  const auto missing = [&](const Thread::Bytes& error) { EXPECT_NOT(error.is_empty()); };

  const auto failed = [&](const Thread::Bytes&) { EXPECT(False); };

  const auto open = [&](const Filesystem::Path<Managed::Bytes>& path) {
    const auto available = [](const Filesystem::Entry&) { return True; };

    const auto unavailable = [](Filesystem::Entry::Failure) { return False; };

    if (!Filesystem::Entry::inspect(path).visit(available, unavailable)) {
      SKIP("The host library fixture is unavailable."_view);
    }

    const auto native = path.get_view().get_view();
    const perimortem_filesystem_view_path record(
        perimortem_view_bytes(native.get_data(), native.get_size()));
    const perimortem_view_bytes symbol(host_symbol.get_data(), host_symbol.get_size());
    EXPECT_EQ(perimortem_validation_library(record, symbol), U32(0));

    const auto first = [&](Process::Library& library) {
      const auto copy = library;
      copy.symbol(host_symbol).visit(found, failed);

      const auto second = [&](Process::Library& other) {
        EXPECT(library.close());
        EXPECT(library.close());
        library.symbol(host_symbol).visit(unexpected, closed);
        other.symbol(host_symbol).visit(found, failed);
        other.symbol("perimortem_validation_missing_symbol"_view).visit(unexpected, missing);
        EXPECT(other.close());
      };

      const auto failed_to_open = [&](const Thread::Bytes&) {
        EXPECT(library.close());
        EXPECT(False);
      };

      Process::Library::open(path.get_view()).visit(second, failed_to_open);
    };

    Process::Library::open(path.get_view()).visit(first, failed);
  };

  const auto invalid = [&] { EXPECT(False); };

  Allocator::Arena arena;
  Filesystem::Path<Managed::Bytes>::decode(host_library, arena).visit(open, invalid);
  EXPECT_EQ(Log::captured_count(), Count(0));

#else

  SKIP("The host does not provide a native dynamic module fixture."_view);

#endif
}
