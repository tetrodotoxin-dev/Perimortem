// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/formats/version.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "validation/tests/serialization/codecs_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::Serialization;
using namespace Toolchain::Validation;

static Harness SerializationVersion = {
  .name = "Serialization::Formats::Version",
};

constexpr auto matches_version = [](const Formats::Version& version) {
  return version == Formats::Version(1, 2, 65535);
};

constexpr auto missing = [] { return False; };

static_assert(Formats::Version::parse("1.2.65535"_view).visit(matches_version, missing));

VALIDATION_TEST(SerializationVersion, c_abi) {
  EXPECT_EQ(perimortem_validation_version(), U32(0));
}

VALIDATION_TEST(SerializationVersion, parse) {
  const auto zero = Formats::Version::parse("0.0.0"_view);
  const auto maximum = Formats::Version::parse("65535.65535.65535"_view);

  const auto is_zero = [](const Formats::Version& version) {
    return version == Formats::Version();
  };

  const auto is_maximum = [](const Formats::Version& version) {
    return version == Formats::Version(65535, 65535, 65535);
  };

  EXPECT(zero.visit(is_zero, missing));
  EXPECT(maximum.visit(is_maximum, missing));
}

VALIDATION_TEST(SerializationVersion, invalid_text) {
  constexpr View::Bytes invalid[] = {
    ""_view,          "1.2"_view,        "1..2"_view,        "1.2."_view,
    "1.2.3.4"_view,   "01.2.3"_view,     "1.02.3"_view,      "1.2.03"_view,
    "1.2.65536"_view, "1.2.3-rc.1"_view, "1.2.3+build"_view, "1.2.3 "_view,
  };

  for (const auto text : invalid) {
    EXPECT_NOT(Formats::Version::parse(text));
  }
}

VALIDATION_TEST(SerializationVersion, comparison) {
  constexpr Formats::Version development(0, 3, 2);
  constexpr Formats::Version next_patch(0, 3, 3);
  constexpr Formats::Version next_minor(0, 4, 0);
  constexpr Formats::Version release(1, 0, 0);

  EXPECT(development < next_patch);
  EXPECT(next_patch < next_minor);
  EXPECT(next_minor < release);
  EXPECT(release > development);
  EXPECT(development != release);
}

VALIDATION_TEST(SerializationVersion, serialize) {
  constexpr Formats::Version version(65535, 65535, 65535);
  Storage::Bytes<Formats::Version::get_max_serialized_size()> output;

  const auto text = version.serialize(output);
  const auto expected = [](View::Bytes value) { return value == "65535.65535.65535"_view; };

  EXPECT(text.visit(expected, missing));
}

VALIDATION_TEST(SerializationVersion, short_output) {
  constexpr Formats::Version version(1, 2, 3);
  Storage::Bytes<4> output = {{'k', 'e', 'e', 'p'}};

  EXPECT_NOT(version.serialize(output));
  EXPECT_TEXT(output, "keep"_view);
}
