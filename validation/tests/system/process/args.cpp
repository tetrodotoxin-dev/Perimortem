// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/args.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/algorithm/search.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "validation/tests/log.hpp"
#include "validation/tests/system/process/args_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Perimortem::Tests;
using namespace Toolchain::Validation;

static Harness SystemArgs = {
  .name = "System::Process::Args",
  .setup = Log::begin,
  .teardown = Log::end,
};

static constexpr Process::Args::Option options[] = {
  {.name = "fast"_view,
   .description = "Enable fast path."_view,
   .rule = Process::Args::Rule(Process::Args::Type::Flag, 0, 1)},
  {.name = "output"_view,
   .description = "Output file."_view,
   .rule = Process::Args::Rule(Process::Args::Type::Text, 0, 1)},
  {.name = "dep"_view,
   .description = "Dependency file."_view,
   .rule = Process::Args::Rule(Process::Args::Type::Text, 0, -1)},
  {.name = "threads"_view,
   .description = "Thread count."_view,
   .rule = Process::Args::Rule(Process::Args::Type::Signed, 0, 1)},
  {.name = "ratio"_view,
   .description = "Ratio value."_view,
   .rule = Process::Args::Rule(Process::Args::Type::Real, 0, 1)},
  {.name = "jobs"_view,
   .description = "Job count."_view,
   .rule = Process::Args::Rule(Process::Args::Type::Unsigned, 0, 1)},
};

static constexpr Process::Args::Configuration
    configuration("Test parser."_view, options, Process::Args::Rule(), View::Bytes());

VALIDATION_TEST(SystemArgs, values) {
  constexpr View::Bytes raw[] = {"demo"_view,         "-fast"_view,        "--output="_view,
                                 "-dep=first"_view,   "--dep=second"_view, "-threads=-8"_view,
                                 "--ratio=0.25"_view, "-jobs=4"_view};

  auto args = Process::Args::parse(raw, configuration);
  EXPECT(args.is_valid());
  EXPECT_TEXT(args["fast"_view][0], "true"_view);
  EXPECT_EQ(args["output"_view].get_size(), Count(1));
  EXPECT(args["output"_view][0].is_empty());
  EXPECT(args["missing"_view].is_empty());

  const auto dependencies = args["dep"_view];
  EXPECT_EQ(dependencies.get_size(), Count(2));
  EXPECT_TEXT(dependencies[0], "first"_view);
  EXPECT_TEXT(dependencies[1], "second"_view);
  EXPECT_TEXT(args["threads"_view][0], "-8"_view);
  EXPECT_TEXT(args["ratio"_view][0], "0.25"_view);
  EXPECT_TEXT(args["jobs"_view][0], "4"_view);
}

VALIDATION_TEST(SystemArgs, types) {
  constexpr View::Bytes invalid[] = {"-fast=maybe"_view, "-threads=8x"_view,
                                     "-jobs=-4"_view,    "-jobs=18446744073709551616"_view,
                                     "-ratio=1e2"_view,  "-threads="_view};

  for (const auto& option : invalid) {
    const View::Bytes raw[] = {"demo"_view, option};

    auto args = Process::Args::parse(raw, configuration);
    EXPECT_NOT(args.is_valid());
  }
}

VALIDATION_TEST(SystemArgs, quotes) {
  constexpr View::Bytes raw[] = {
    "demo"_view,       "two words"_view, "--dep=two words"_view, "-output=\"two words\""_view,
    "say \"hi\""_view, "a\\\"b"_view};

  constexpr Process::Args::Configuration config(
      View::Bytes(), options, Process::Args::Rule(Process::Args::Type::Text, 0, -1), View::Bytes());
  auto args = Process::Args::parse(raw, config);
  EXPECT(args.is_valid());
  EXPECT_TEXT(args["dep"_view][0], "two words"_view);
  EXPECT_TEXT(args["output"_view][0], "\"two words\""_view);
  EXPECT_EQ(args.get_positional_count(), Count(3));

  const auto same = [&](View::Bytes value) { EXPECT_TEXT(value, "a\\\"b"_view); };

  const auto missing = [&] { EXPECT(False); };

  args.get_positional(2).visit(same, missing);
}

VALIDATION_TEST(SystemArgs, malformed) {
  constexpr View::Bytes invalid[] = {
    "-other"_view, "source.ttx"_view, "--"_view, "-=value"_view, "---fast"_view};

  for (const auto& option : invalid) {
    const View::Bytes raw[] = {"demo"_view, option, "-help"_view};

    auto args = Process::Args::parse(raw, configuration);
    EXPECT_NOT(args.is_valid());
    EXPECT_TEXT(args["help"_view][0], "true"_view);
    EXPECT_NOT(args.get_help().is_empty());
    EXPECT(Log::error_contains("unrecognized arg"_view));
  }
}

VALIDATION_TEST(SystemArgs, occurrences) {
  constexpr Process::Args::Option repeated[] = {
    {.name = "dep"_view,
     .description = "Dependency."_view,
     .rule = Process::Args::Rule(Process::Args::Type::Text, 2, 1)}};

  const Process::Args::Configuration config(
      View::Bytes(), repeated, Process::Args::Rule(), View::Bytes());
  constexpr View::Bytes raw[] = {"demo"_view,   "--help"_view, "-dep=a"_view,
                                 "-dep=b"_view, "-dep=c"_view, "-dep=d"_view};

  for (Count count = 0; count <= 4; ++count) {
    const View::Vector<View::Bytes> input(raw[0], count + 2);
    auto args = Process::Args::parse(input, config);
    EXPECT_EQ(args.is_valid(), Bool(count == 2 || count == 3));
    EXPECT_TEXT(args["help"_view][0], "true"_view);
  }

  constexpr View::Bytes duplicate[] = {"demo"_view, "-fast"_view, "--fast=false"_view};

  auto args = Process::Args::parse(duplicate, configuration);
  EXPECT_NOT(args.is_valid());
}

VALIDATION_TEST(SystemArgs, positional) {
  constexpr Process::Args::Configuration config(
      View::Bytes(), View::Vector<Process::Args::Option>(),
      Process::Args::Rule(Process::Args::Type::Signed, 2, 0), "Source number."_view);
  constexpr View::Bytes raw[] = {"demo"_view, "-12"_view, "5"_view, "6"_view};

  auto args = Process::Args::parse(View::Vector<View::Bytes>(raw[0], 3), config);
  EXPECT(args.is_valid());
  EXPECT_EQ(args.get_positional_count(), Count(2));
  EXPECT_NOT(args.get_positional(2));
  EXPECT(args[""_view].is_empty());

  const auto found = [&](View::Bytes value) { EXPECT_TEXT(value, "-12"_view); };

  const auto missing = [&] { EXPECT(False); };

  args.get_positional(0).visit(found, missing);
  EXPECT(Algorithm::Search::match(args.get_help(), "<value>  Source number."_view));

  auto too_few = Process::Args::parse(View::Vector<View::Bytes>(raw[0], 2), config);
  auto too_many = Process::Args::parse(raw, config);
  EXPECT_NOT(too_few.is_valid());
  EXPECT_NOT(too_many.is_valid());

  constexpr View::Bytes invalid[] = {"demo"_view, ""_view, "abc"_view};

  auto bad_value = Process::Args::parse(invalid, config);
  EXPECT_NOT(bad_value.is_valid());
  EXPECT_EQ(bad_value.get_positional_count(), Count(0));
}

VALIDATION_TEST(SystemArgs, owns_input) {
  const Count allocated = Perimortem::Memory::Allocator::Bibliotheca::allocated_memory();
  Storage::Bytes<10> program("/tmp/demo"_view);
  Storage::Bytes<13> argument("-output=out.a"_view);
  Storage::Bytes<6> name("output"_view);
  Storage::Bytes<12> description("Output file."_view);
  Storage::Bytes<12> summary("Test parser."_view);
  const View::Bytes invocation[] = {program.get_view().slice(0, 9), argument.get_view()};

  const Process::Args::Option option(
      name.get_view(), description.get_view(),
      Process::Args::Rule(Process::Args::Type::Text, 1, 0));
  const Process::Args::Configuration config(
      summary.get_view(), View::Vector<Process::Args::Option>(option, 1), Process::Args::Rule(),
      View::Bytes());
  {
    const auto args = Process::Args::parse(invocation, config);

    program[5] = 'x';
    argument[8] = 'x';
    name[0] = 'x';
    description[0] = 'x';
    summary[0] = 'x';

    EXPECT(args.is_valid());
    EXPECT_TEXT(args["output"_view][0], "out.a"_view);
    const auto help = args.get_help();
    constexpr auto usage = "usage: demo [arguments]"_view;
    EXPECT_EQ(help.slice(0, usage.get_size()), usage);
    EXPECT(Algorithm::Search::match(help, "Test parser."_view));
    EXPECT(Algorithm::Search::match(help, "Output file."_view));
    EXPECT_EQ(help.get_data(), args.get_help().get_data());
  }

  EXPECT_EQ(Perimortem::Memory::Allocator::Bibliotheca::allocated_memory(), allocated);
}

VALIDATION_TEST(SystemArgs, help) {
  constexpr Process::Args::Option custom[] = {
    {.name = "help"_view,
     .description = "Ignored replacement."_view,
     .rule = Process::Args::Rule(Process::Args::Type::Flag, 0, 1)}};

  const Process::Args::Configuration config(
      View::Bytes(), custom, Process::Args::Rule(), View::Bytes());
  constexpr View::Bytes raw[] = {"demo"_view, "-help"_view, "--help=false"_view};

  auto args = Process::Args::parse(raw, config);
  EXPECT(args.is_valid());
  EXPECT_TEXT(args["help"_view][0], "true"_view);
  EXPECT_TEXT(args["help"_view][1], "false"_view);
  EXPECT(Algorithm::Search::match(args.get_help(), "Show this help."_view));

  auto fallback = Process::Args::parse({}, configuration);
  EXPECT(fallback.is_valid());
  const auto text = fallback.get_help();
  constexpr auto prefix = "usage: "_view;
  EXPECT_EQ(text.slice(0, prefix.get_size()), prefix);
  const auto arguments = Algorithm::Search::match(text, " [arguments]\n"_view);
  const auto after_program = [prefix](Count index) { return index > prefix.get_size(); };

  const auto missing = [] { return false; };

  EXPECT(arguments.visit(after_program, missing));
  EXPECT_EQ(Log::captured_count(), Count(0));
}

VALIDATION_TEST(SystemArgs, c_abi) {
  EXPECT_EQ(perimortem_validation_args(), U32(0));
}
