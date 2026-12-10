// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/formats/version.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Serialization;
using namespace Toolchain::Validation;

static Harness SerializationVersion = {
  .name = "Serialization::Formats::Version",
};

static_assert(Formats::Version<>::get_component_count() == 2);
constexpr auto value_visitor = [](const Formats::Version<4>& selected) {
  return selected == Formats::Version<4>{{1, 2, 0, 0}};
};

constexpr auto missing_value_visitor = []() { return False; };

static_assert(Formats::Version<4>::parse("1.2"_view).visit(value_visitor, missing_value_visitor));

VALIDATION_TEST(SerializationVersion, component_extent) {
  constexpr Formats::Version<> empty;
  constexpr Formats::Version<1> single = {{7}};

  constexpr Formats::Version<4> extended = {{1, 2}};

  EXPECT((empty == Formats::Version<>{{0, 0}}));
  EXPECT_EQ(single.get_components()[0], U16(7));
  EXPECT((extended == Formats::Version<4>{{1, 2, 0, 0}}));
  EXPECT_EQ(extended.get_components().get_size(), 4);
}

VALIDATION_TEST(SerializationVersion, comparison) {
  constexpr Formats::Version<3> development = {{0, 3, 2}};

  constexpr Formats::Version<3> next_patch = {{0, 3, 3}};

  constexpr Formats::Version<3> next_minor = {{0, 4, 0}};

  constexpr Formats::Version<3> release = {{1, 0, 0}};

  EXPECT(development < next_patch);
  EXPECT(next_patch < next_minor);
  EXPECT(next_minor < release);
  EXPECT(development < release);
  EXPECT(release > development);
  EXPECT(development != release);
}

VALIDATION_TEST(SerializationVersion, parse_zero_fills_missing_components) {
  auto single = Formats::Version<4>::parse("1"_view);
  auto pair = Formats::Version<4>::parse("1.2"_view);
  auto complete = Formats::Version<4>::parse("1.2.3.4"_view);

  ASSERT(single);
  ASSERT(pair);
  ASSERT(complete);

  auto check_single = [&](const Formats::Version<4>& selected) {
    EXPECT((selected == Formats::Version<4>{{1, 0, 0, 0}}));
  };

  auto missing_single = []() {};

  single.visit(check_single, missing_single);

  auto check_pair = [&](const Formats::Version<4>& selected) {
    EXPECT((selected == Formats::Version<4>{{1, 2, 0, 0}}));
  };

  auto missing_pair = []() {};

  pair.visit(check_pair, missing_pair);

  auto check_complete = [&](const Formats::Version<4>& selected) {
    EXPECT((selected == Formats::Version<4>{{1, 2, 3, 4}}));
  };

  auto missing_complete = []() {};

  complete.visit(check_complete, missing_complete);
}

VALIDATION_TEST(SerializationVersion, parse_stops_before_nonnumeric_suffix) {
  auto separated = Formats::Version<3>::parse("1.2.A"_view);
  auto adjacent = Formats::Version<3>::parse("1.2beta"_view);

  ASSERT(separated);
  ASSERT(adjacent);

  auto check_separated = [&](const Formats::Version<3>& selected) {
    EXPECT((selected == Formats::Version<3>{{1, 2, 0}}));
  };

  auto missing_separated = []() {};

  separated.visit(check_separated, missing_separated);

  auto check_adjacent = [&](const Formats::Version<3>& selected) {
    EXPECT((selected == Formats::Version<3>{{1, 2, 0}}));
  };

  auto missing_adjacent = []() {};

  adjacent.visit(check_adjacent, missing_adjacent);
}

VALIDATION_TEST(SerializationVersion, parse_rejects_narrowing) {
  EXPECT_NOT(Formats::Version<1>::parse("1.2"_view));
  EXPECT_NOT(Formats::Version<2>::parse("1.2.3"_view));
  EXPECT_NOT(Formats::Version<3>::parse("1.2.3.4"_view));
}

VALIDATION_TEST(SerializationVersion, parse_rejects_invalid_components) {
  EXPECT_NOT(Formats::Version<>::parse(""_view));
  EXPECT_NOT(Formats::Version<>::parse(".1"_view));
  EXPECT_NOT(Formats::Version<>::parse("A"_view));
  EXPECT_NOT(Formats::Version<>::parse("01.2"_view));
  EXPECT_NOT(Formats::Version<>::parse("1.02"_view));
  EXPECT_NOT(Formats::Version<>::parse("65536.0"_view));
  EXPECT_NOT(Formats::Version<>::parse("0.65536"_view));
}

VALIDATION_TEST(SerializationVersion, serialize_exact_component_extent) {
  auto parsed = Formats::Version<4>::parse("1.2"_view);
  Storage::Bytes<Formats::Version<4>::get_max_serialized_size()> output;

  ASSERT(parsed);

  auto value_visitor = [&](const Formats::Version<4>& selected) {
    auto serialized = selected.serialize(output);
    ASSERT(serialized);

    auto value_visitor = [&](View::Bytes text) { EXPECT_TEXT(text, "1.2.0.0"_view); };

    auto missing_value_visitor = []() {};

    serialized.visit(value_visitor, missing_value_visitor);
  };

  auto missing_value_visitor = []() {};

  parsed.visit(value_visitor, missing_value_visitor);
}

VALIDATION_TEST(SerializationVersion, serialize_component_limit) {
  constexpr Formats::Version<4> version = {
    {U16(-1), U16(-1), U16(-1), U16(-1)},
  };

  Storage::Bytes<Formats::Version<4>::get_max_serialized_size()> output;
  auto serialized = version.serialize(output);

  ASSERT(serialized);

  auto value_visitor = [&](View::Bytes text) { EXPECT_TEXT(text, "65535.65535.65535.65535"_view); };

  auto missing_value_visitor = []() {};

  serialized.visit(value_visitor, missing_value_visitor);
}

VALIDATION_TEST(SerializationVersion, serialize_preserves_small_output) {
  constexpr Formats::Version<2> version = {{12, 34}};

  Storage::Bytes<4> output = {{'k', 'e', 'e', 'p'}};

  EXPECT_NOT(version.serialize(output));
  EXPECT_TEXT(output, "keep"_view);
}
