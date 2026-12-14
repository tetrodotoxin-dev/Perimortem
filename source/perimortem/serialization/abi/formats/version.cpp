// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/abi/formats/version.h"

#include "perimortem/serialization/formats/version.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Serialization;

static_assert(
    Formats::Version::get_max_serialized_size() == PERIMORTEM_VERSION_MAX_SERIALIZED_SIZE);

static constexpr auto from_abi(perimortem_version version) -> Formats::Version {
  return Formats::Version(version.major, version.minor, version.patch);
}

auto perimortem_version_parse(perimortem_view_bytes source) -> perimortem_option_version {
  if (!source.data) {
    return {};
  }

  const auto present = [](const Formats::Version& version) {
    const perimortem_version value(version.get_major(), version.get_minor(), version.get_patch());
    return perimortem_option_version(value, 1);
  };

  const auto absent = [] { return perimortem_option_version(); };

  return Formats::Version::parse(View::Bytes(source.data[0], source.size)).visit(present, absent);
}

auto perimortem_version_serialize(perimortem_version source, perimortem_access_bytes destination)
    -> perimortem_option_view_bytes {
  if (!destination.data) {
    return {};
  }

  const auto present = [](View::Bytes text) {
    return perimortem_option_view_bytes(text.get_data(), text.get_size());
  };

  const auto absent = [] { return perimortem_option_view_bytes(); };

  return from_abi(source)
      .serialize(Access::Bytes(destination.data[0], destination.size))
      .visit(present, absent);
}

auto perimortem_version_equal(perimortem_version left, perimortem_version right) -> U8 {
  return (from_abi(left) == from_abi(right)).value;
}

auto perimortem_version_less(perimortem_version left, perimortem_version right) -> U8 {
  return (from_abi(left) < from_abi(right)).value;
}
