// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/args.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/algorithm/search.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/managed/map.hpp"
#include "validation/tests/log.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Tests;
using namespace Toolchain::Validation;

static Harness SystemArgs = {
  .name = "System::Process::Args",
  .setup =
      []() {
        Log::begin();
        Diagnostics::Log::set_level(Diagnostics::Log::Level::Info);
      },

  .teardown =
      []() {
        Log::end();
        Diagnostics::Log::set_level(Diagnostics::Log::Level::Info);
      },
};

static auto test_config(Allocator::Arena& arena) -> ::Perimortem::Memory::Managed::
    Map<::Perimortem::Core::View::Bytes, ::Perimortem::Core::View::Bytes> {
  ::Perimortem::Memory::Managed::Map<
      ::Perimortem::Core::View::Bytes, ::Perimortem::Core::View::Bytes>
      config(arena);
  config.insert("fast"_view, "Enable fast path."_view);
  config.insert("output"_view, "Output file."_view);
  config.insert("dep"_view, "Dependency file."_view);
  config.insert("threads"_view, "Thread count."_view);
  config.insert("ratio"_view, "Ratio value."_view);
  return config;
}

static auto parse(Allocator::Arena& arena, View::Vector<View::Bytes> arguments)
    -> Process::Args::Values {
  return Process::Args::parse(arena, test_config(arena), arguments);
}

static auto values_for(const Process::Args::Values& args, View::Bytes name)
    -> View::Vector<View::Bytes> {
  auto reference_visitor = [](const auto& values) { return values.get_view(); };

  auto none_visitor = []() { return View::Vector<View::Bytes>(); };

  return args.find(name).visit(reference_visitor, none_visitor);
}

static auto value_count(const Process::Args::Values& args, View::Bytes name) -> Count {
  return values_for(args, name).get_size();
}

static auto value_at(const Process::Args::Values& args, View::Bytes name, Count index = 0)
    -> View::Bytes {
  View::Vector<View::Bytes> values = values_for(args, name);
  if (index >= values.get_size()) {
    return View::Bytes();
  }

  return values.get_data()[index];
}

static constexpr View::Bytes help_prefix =
    "usage: demo [arguments]\n\n"
    "Test parser.\n\n"
    "arguments:\n"_view;

static constexpr Storage::Vector<View::Bytes, 6> help_entries = {
  {"  -dep      Dependency file.\n"_view, "  -threads  Thread count.\n"_view,
   "  -output   Output file.\n"_view, "  -ratio    Ratio value.\n"_view,
   "  -fast     Enable fast path.\n"_view, "  -help     Show this help.\n"_view}};

static auto matches_help(View::Bytes message) -> Bool {
  if (Algorithm::Search::match(message, help_prefix) != 0) {
    return False;
  }

  Count expected_size = help_prefix.get_size();
  for (Count index = 0; index < help_entries.get_size(); index++) {
    View::Bytes entry = help_entries[index];
    if (Algorithm::Search::match(message, entry) == Count(-1)) {
      return False;
    }

    expected_size += entry.get_size();
  }

  return message.get_size() == expected_size;
}

VALIDATION_TEST(SystemArgs, basic_parse) {
  constexpr Storage::Vector<View::Bytes, 6> raw = {
    {"demo"_view, "-fast"_view, "-output=out.a"_view, "-dep=dep.ttx"_view, "-threads=-8"_view,
     "-ratio=0.25"_view}};

  Allocator::Arena arena;

  Process::Args::Values parsed = parse(arena, raw);
  ASSERT_NOT(parsed.is_empty());
  EXPECT(parsed.contains("fast"_view));
  EXPECT_EQ(value_count(parsed, "fast"_view), Count(1));
  EXPECT_TEXT(value_at(parsed, "fast"_view), "true"_view);
  EXPECT_TEXT(value_at(parsed, "threads"_view), "-8"_view);
  EXPECT_TEXT(value_at(parsed, "ratio"_view), "0.25"_view);
  EXPECT_TEXT(value_at(parsed, "output"_view), "out.a"_view);
  EXPECT_TEXT(value_at(parsed, "dep"_view), "dep.ttx"_view);
}

VALIDATION_TEST(SystemArgs, help_text) {
  constexpr Storage::Vector<View::Bytes, 2> raw = {{"/tmp/demo"_view, "-help"_view}};

  Allocator::Arena arena;
  ::Perimortem::Memory::Managed::Map<
      ::Perimortem::Core::View::Bytes, ::Perimortem::Core::View::Bytes>
      config = test_config(arena);
  config.insert("help"_view, "Ignored replacement."_view);

  Process::Args::Values parsed = Process::Args::parse(arena, config, raw);
  ASSERT(parsed.contains("help"_view));
  EXPECT_TEXT(value_at(parsed, "help"_view), "true"_view);
  Process::Args::log_help(arena, "Test parser."_view, config, raw);
  EXPECT(matches_help(Log::captured_message()));
}

VALIDATION_TEST(SystemArgs, help_without_arguments) {
  Allocator::Arena arena;
  const auto config = test_config(arena);

  Process::Args::log_help(arena, "Test parser."_view, config, {});

  constexpr auto prefix = "usage: "_view;
  const auto message = Log::captured_message();
  EXPECT_EQ(message.slice(0, prefix.get_size()), prefix);
  const auto arguments = Algorithm::Search::match(message, " [arguments]\n"_view);
  EXPECT(arguments != Count(-1));
  EXPECT(arguments > prefix.get_size());
}

VALIDATION_TEST(SystemArgs, double_dash_help) {
  constexpr Storage::Vector<View::Bytes, 2> raw = {{"demo"_view, "--help"_view}};

  Allocator::Arena arena;
  ::Perimortem::Memory::Managed::Map<
      ::Perimortem::Core::View::Bytes, ::Perimortem::Core::View::Bytes>
      config = test_config(arena);

  Process::Args::Values parsed = Process::Args::parse(arena, config, raw);
  ASSERT(parsed.contains("help"_view));
  EXPECT_TEXT(value_at(parsed, "help"_view), "true"_view);
  Process::Args::log_help(arena, "Test parser."_view, config, raw);
  EXPECT(matches_help(Log::captured_message()));
}

VALIDATION_TEST(SystemArgs, help_keeps_parsing) {
  constexpr Storage::Vector<View::Bytes, 4> raw = {
    {"demo"_view, "-help"_view, "-fast"_view, "-output=out.a"_view}};

  Allocator::Arena arena;

  Process::Args::Values parsed = parse(arena, raw);
  ASSERT(parsed.contains("help"_view));
  EXPECT(parsed.contains("fast"_view));
  EXPECT_TEXT(value_at(parsed, "help"_view), "true"_view);
  EXPECT_TEXT(value_at(parsed, "fast"_view), "true"_view);
  EXPECT_TEXT(value_at(parsed, "output"_view), "out.a"_view);
}

VALIDATION_TEST(SystemArgs, empty_value) {
  constexpr Storage::Vector<View::Bytes, 2> raw = {{"demo"_view, "-output="_view}};

  Allocator::Arena arena;

  Process::Args::Values parsed = parse(arena, raw);
  ASSERT_NOT(parsed.is_empty());
  EXPECT_TEXT(value_at(parsed, "output"_view), ""_view);
}

VALIDATION_TEST(SystemArgs, unknown_arg) {
  constexpr Storage::Vector<View::Bytes, 3> raw = {
    {"demo"_view, "-other"_view, "-output=out"_view}};

  Allocator::Arena arena;

  Diagnostics::Log::set_level(Diagnostics::Log::Level::Error);

  Process::Args::Values parsed = parse(arena, raw);
  ASSERT(parsed.is_empty());
  EXPECT(Log::error_contains("unrecognized arg -other"_view));
}

VALIDATION_TEST(SystemArgs, bare_value) {
  constexpr Storage::Vector<View::Bytes, 3> raw = {
    {"demo"_view, "-output=out"_view, "source.ttx"_view}};

  Allocator::Arena arena;

  Diagnostics::Log::set_level(Diagnostics::Log::Level::Error);

  Process::Args::Values parsed = parse(arena, raw);
  ASSERT(parsed.is_empty());
  EXPECT(Log::error_contains("unrecognized arg source.ttx"_view));
}

VALIDATION_TEST(SystemArgs, repeated_values) {
  constexpr Storage::Vector<View::Bytes, 4> raw = {
    {"demo"_view, "-output=out"_view, "-dep=a.ttx"_view, "-dep=b.ttx"_view}};

  Allocator::Arena arena;

  Process::Args::Values parsed = parse(arena, raw);
  ASSERT_NOT(parsed.is_empty());
  ASSERT_EQ(value_count(parsed, "dep"_view), Count(2));
  EXPECT_TEXT(value_at(parsed, "dep"_view, 0), "a.ttx"_view);
  EXPECT_TEXT(value_at(parsed, "dep"_view, 1), "b.ttx"_view);
}

VALIDATION_TEST(SystemArgs, retains_authored_values) {
  Storage::Bytes<13> output("-output=out.a"_view);
  Storage::Vector<View::Bytes, 2> raw = {{"demo"_view, output.get_view()}};

  Allocator::Arena arena;
  Process::Args::Values parsed = parse(arena, raw);
  for (Count index = 0; index < output.get_size(); index++) {
    output[index] = U8('x');
  }

  EXPECT_TEXT(value_at(parsed, "output"_view), "out.a"_view);
}

VALIDATION_TEST(SystemArgs, positional_values) {
  constexpr Storage::Vector<View::Bytes, 3> raw = {
    {"demo"_view, "first.ttx"_view, "second.ttx"_view}};

  Allocator::Arena arena;
  ::Perimortem::Memory::Managed::Map<
      ::Perimortem::Core::View::Bytes, ::Perimortem::Core::View::Bytes>
      config(arena);
  config.insert(""_view, "Source file."_view);

  Process::Args::Values parsed = Process::Args::parse(arena, config, raw);
  ASSERT_EQ(value_count(parsed, ""_view), Count(2));
  EXPECT_TEXT(value_at(parsed, ""_view, 0), "first.ttx"_view);
  EXPECT_TEXT(value_at(parsed, ""_view, 1), "second.ttx"_view);

  Process::Args::log_help(arena, View::Bytes(), config, raw);
  EXPECT(
      Algorithm::Search::match(Log::captured_message(), "  <value>  Source file.\n"_view) !=
      Count(-1));
}

VALIDATION_TEST(SystemArgs, dash_only) {
  constexpr Storage::Vector<View::Bytes, 2> raw = {{"demo"_view, "--"_view}};

  Allocator::Arena arena;
  ::Perimortem::Memory::Managed::Map<
      ::Perimortem::Core::View::Bytes, ::Perimortem::Core::View::Bytes>
      config = test_config(arena);
  config.insert(""_view, "Source file."_view);

  Diagnostics::Log::set_level(Diagnostics::Log::Level::Error);

  Process::Args::Values parsed = Process::Args::parse(arena, config, raw);
  ASSERT(parsed.is_empty());
  EXPECT(Log::error_contains("unrecognized arg --"_view));
}
