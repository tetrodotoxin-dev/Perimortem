// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/thread.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "validation/tests/log.hpp"
#include "validation/tests/system/process/thread_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Perimortem::Tests;
using namespace Toolchain::Validation;

template <typename callback_type>
concept ValidThreadCallback =
    requires(callback_type& callback) { Process::Thread::start(View::Bytes(), callback); };

static_assert(ValidThreadCallback<Process::Thread::Function>);
static_assert(!ValidThreadCallback<decltype(nullptr)>);

static Harness SystemProcessThread = {
  .name = "System::Process::Thread",
  .setup =
      []() {
        Log::begin();
        Diagnostics::Log::set_level(Diagnostics::Log::Level::Debug);
      },

  .teardown =
      []() {
        Diagnostics::Log::set_level(Diagnostics::Log::Level::Info);
        Log::end();
      },
};

struct ThreadResult {
  Count invocations = 0;
};

static auto record_invocation(void* context) -> void {
  auto& result = *Data::cast<ThreadResult>(context);
  result.invocations++;
}

static_assert(__is_same(
    decltype(Process::Thread::start(View::Bytes(), record_invocation)),
    ::Perimortem::Core::Storage::Result<
        ::Perimortem::System::Process::Thread,
        ::Perimortem::System::Process::Thread::StartFailure>));

VALIDATION_TEST(SystemProcessThread, invokes_borrowed_context) {
  ThreadResult thread_result;
  auto started =
      Process::Thread::start("context.validation"_view, record_invocation, &thread_result);
  auto value_visitor = [](Process::Thread& thread) { thread.join(); };

  auto error_visitor = [&](Process::Thread::StartFailure) { EXPECT(false); };

  started.visit(value_visitor, error_visitor);

  EXPECT_EQ(thread_result.invocations, Count(1));
  EXPECT_EQ(Log::captured_count(), Count(2));
  EXPECT_EQ(Log::captured_message(), "Process::Thread completed."_view);
}

VALIDATION_TEST(SystemProcessThread, destruction_joins) {
  ThreadResult thread_result;
  {
    auto started =
        Process::Thread::start("destruction.validation"_view, record_invocation, &thread_result);
    auto value_visitor = [](Process::Thread&) {};

    auto error_visitor = [&](Process::Thread::StartFailure) { EXPECT(false); };

    started.visit(value_visitor, error_visitor);
  }

  EXPECT_EQ(thread_result.invocations, Count(1));
  EXPECT_EQ(Log::captured_count(), Count(2));
  EXPECT_EQ(Log::captured_message(), "Process::Thread completed."_view);
}

static auto suppress_debug(void*) -> void {
  Diagnostics::Log::set_level(Diagnostics::Log::Level::Info);
}

VALIDATION_TEST(SystemProcessThread, completion_uses_callback_level) {
  auto started = Process::Thread::start("level.validation"_view, suppress_debug);
  const auto join = [](Process::Thread& thread) { thread.join(); };

  const auto failed = [&](Process::Thread::StartFailure) { EXPECT(False); };

  started.visit(join, failed);
  EXPECT_EQ(Log::captured_count(), Count(1));
  EXPECT_EQ(Log::captured_message(), "Process::Thread started."_view);
}

VALIDATION_TEST(SystemProcessThread, move_transfers_join) {
  ThreadResult thread_result;
  auto started = Process::Thread::start("move.validation"_view, record_invocation, &thread_result);
  Process::Thread target;
  auto value_visitor = [&](Process::Thread& source) {
    target = Data::take(source);
    source.join();
  };

  auto error_visitor = [&](Process::Thread::StartFailure) { EXPECT(false); };

  started.visit(value_visitor, error_visitor);
  target.join();

  EXPECT_EQ(thread_result.invocations, Count(1));
  EXPECT_EQ(Log::captured_count(), Count(2));
  EXPECT_EQ(Log::captured_message(), "Process::Thread completed."_view);
}

VALIDATION_TEST(SystemProcessThread, capacity_is_a_nonzero_scheduling_hint) {
  static_assert(__is_same(decltype(Process::Thread::capacity()), Count));
  EXPECT(Process::Thread::capacity() >= Count(1));
}

VALIDATION_TEST(SystemProcessThread, c_abi) {
  EXPECT_EQ(perimortem_validation_thread(), U32(0));
}
