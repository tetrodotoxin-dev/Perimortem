// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/library.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "perimortem/system/filesystem/path.hpp"
#include "validation/tests/log.hpp"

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
  const auto unexpected = [&](Process::Library&) { EXPECT(False); };

  const auto failed = [&](const Thread::Bytes& error) { EXPECT_NOT(error.is_empty()); };

  const auto open = [&](const Filesystem::Path<>& path) {
    Process::Library::open(path).visit(unexpected, failed);
  };

  const auto invalid = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[work]:/perimortem_validation_missing_library"_view)
      .visit(open, invalid);
  EXPECT_EQ(Log::captured_count(), Count(0));
}

#endif

VALIDATION_TEST(SystemProcessLibrary, symbol_and_move_lifetime) {

#if defined(TOOLCHAIN_LINUX) || defined(TOOLCHAIN_WINDOWS)

  const auto inspect = [&](Process::Library& library) {
    Process::Library moved(Data::take(library));
    const auto found = [&](void* address) { EXPECT(address); };

    const auto failed = [&](const Thread::Bytes&) { EXPECT(False); };

    moved.symbol(host_symbol).visit(found, failed);

    const auto unexpected = [&](void*) { EXPECT(False); };

    const auto empty = [&](const Thread::Bytes& error) {
      EXPECT_EQ(error.get_view(), "Library has no module handle."_view);
    };

    library.symbol(host_symbol).visit(unexpected, empty);

    const auto missing = [&](const Thread::Bytes& error) { EXPECT_NOT(error.is_empty()); };

    moved.symbol("perimortem_validation_missing_symbol"_view).visit(unexpected, missing);
  };

  const auto failed = [&](const Thread::Bytes&) { EXPECT(False); };

  const auto open = [&](const Filesystem::Path<Managed::Bytes>& path) {
    const auto available = [](const Filesystem::Entry&) { return True; };

    const auto unavailable = [](Filesystem::Entry::Failure) { return False; };

    if (!Filesystem::Entry::inspect(path).visit(available, unavailable)) {
      SKIP("The host library fixture is unavailable."_view);
    }

    Process::Library::open(path.get_view()).visit(inspect, failed);
  };

  const auto invalid = [&] { EXPECT(False); };

  Allocator::Arena arena;
  Filesystem::Path<Managed::Bytes>::decode(host_library, arena).visit(open, invalid);
  EXPECT_EQ(Log::captured_count(), Count(0));

#else

  SKIP("The host does not provide a native dynamic module fixture."_view);

#endif
}
