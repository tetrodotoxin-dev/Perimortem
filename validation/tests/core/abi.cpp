// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/core/abi.h"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/identity/uuid.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/view/vector.hpp"
#include "perimortem/system/process/thread.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Toolchain::Validation;

// The public C records remain plain values that C++ can copy without invoking language specific
// lifetime behavior.
static_assert(__is_standard_layout(perimortem_view_bytes));
static_assert(__is_trivially_copyable(perimortem_view_bytes));
static_assert(__is_trivial(perimortem_view_bytes));
static_assert(__is_aggregate(perimortem_view_bytes));
static_assert(__is_standard_layout(perimortem_access_bytes));
static_assert(__is_trivially_copyable(perimortem_access_bytes));
static_assert(__is_trivial(perimortem_access_bytes));
static_assert(__is_aggregate(perimortem_access_bytes));
static_assert(__is_standard_layout(perimortem_uuid));
static_assert(__is_trivially_copyable(perimortem_uuid));
static_assert(__is_trivial(perimortem_uuid));
static_assert(__is_aggregate(perimortem_uuid));

static_assert(sizeof(View::Bytes) == sizeof(perimortem_view_bytes));
static_assert(alignof(View::Bytes) == alignof(perimortem_view_bytes));
static_assert(!__is_constructible(View::Bytes, const U8*, Count));
static_assert(!__is_constructible(View::Bytes, U8&&, Count));
static_assert(!__is_constructible(View::Bytes, U8 (&&)[3]));
static_assert(!__is_constructible(View::Vector<U8>, const U8*, Count));
static_assert(!__is_constructible(View::Vector<U8>, U8&&, Count));
static_assert(!__is_constructible(View::Vector<U8>, U8 (&&)[3]));
static_assert(sizeof(Access::Bytes) == sizeof(perimortem_access_bytes));
static_assert(alignof(Access::Bytes) == alignof(perimortem_access_bytes));
static_assert(sizeof(perimortem_option_view_bytes) == 16);
static_assert(sizeof(perimortem_option_access_bytes) == 16);
static_assert(sizeof(Storage::Option<View::Bytes>) == sizeof(perimortem_option_view_bytes));
static_assert(sizeof(Storage::Option<Access::Bytes>) == sizeof(perimortem_option_access_bytes));
static_assert(!__is_constructible(Access::Bytes, U8&&, Count));
static_assert(!__is_constructible(Access::Bytes, U8 (&&)[3]));
static_assert(sizeof(Identity::Uuid) == sizeof(perimortem_uuid));
static_assert(alignof(Identity::Uuid) == alignof(perimortem_uuid));
constexpr auto empty_records = [] {
  View::Bytes view;
  Identity::Uuid uuid;
  return view.is_empty() && !uuid.is_set();
};

static_assert(empty_records());

constexpr auto byte_view_record = [] {
  U8 data[] = {1, 2, 3};

  View::Bytes view(data);

  return view.get_size() == 3 && view[1] == 2 && view[3] == 0;
};

static_assert(byte_view_record());

constexpr auto vector_view_record = [] {
  U32 data[] = {1, 2, 3};

  View::Vector<U32> view(data);
  return view.get_size() == 3 && view[1] == 2 && view[3] == 0;
};

static_assert(vector_view_record());

constexpr auto byte_access_record = [] {
  U8 data[] = {1, 2, 3};

  Access::Bytes access(data);
  auto selected = access[1];
  if (!selected) {
    return false;
  }

  auto reference_visitor = [](U8& value) { value = 4; };

  auto missing_reference_visitor = []() {};

  selected.visit(reference_visitor, missing_reference_visitor);
  return data[1] == 4;
};

static_assert(byte_access_record());

static Harness CoreAbi = {
  .name = "Core::ABI",
};

VALIDATION_TEST(CoreAbi, c_records) {
  U8 data[] = {1, 2, 3};

  const auto read = perimortem_test_view(data, 3);
  const View::Bytes view(read.data[0], read.size);
  EXPECT_EQ(view.get_data(), data);
  EXPECT_EQ(view.get_size(), Count(3));

  const auto writable = perimortem_test_access(data, 3);
  Access::Bytes access(*writable.data, writable.size);
  const auto write = [](U8& value) { value = 4; };

  const auto unavailable = []() {};

  access[1].visit(write, unavailable);
  EXPECT_EQ(data[1], 4);

  auto record = perimortem_test_uuid(5, 6);
  const Identity::Uuid uuid(record.high, record.low);
  record.high = 0;
  record.low = 0;
  EXPECT_EQ(uuid, Identity::Uuid(5, 6));
  EXPECT(uuid != Identity::Uuid(record.high, record.low));
}

VALIDATION_TEST(CoreAbi, c_exports) {
  EXPECT_EQ(perimortem_test_core_exports(), U32(0));
}

VALIDATION_TEST(CoreAbi, c_vectors) {
  EXPECT_EQ(perimortem_test_vector_exports(), U32(0));
}

static auto write_log(void*) -> void {
  constexpr Diagnostics::Source source("file"_view, 42, 7, "function"_view);
  Diagnostics::Log::error("message"_view, source);
}

VALIDATION_TEST(CoreAbi, c_log_sink) {
  const auto previous_sink = Diagnostics::Log::get_sink();
  const auto previous_level = Diagnostics::Log::get_level();
  U32 matches = 0;
  perimortem_test_capture_log(&matches);
  Diagnostics::Log::set_level(Diagnostics::Log::Level::Error);
  Diagnostics::Log::warning("filtered"_view);
  write_log(nullptr);

  auto started = Process::Thread::start("abi.log"_view, write_log);
  perimortem_test_clear_log();

  const auto join = [](Process::Thread& thread) { thread.join(); };

  const auto failed = [&](Process::Thread::StartFailure) { EXPECT(false); };

  started.visit(join, failed);

  EXPECT_NOT(Diagnostics::Log::get_sink());
  write_log(nullptr);
  EXPECT_EQ(matches, U32(2));
  Diagnostics::Log::set_sink(previous_sink);
  Diagnostics::Log::set_level(previous_level);
}
