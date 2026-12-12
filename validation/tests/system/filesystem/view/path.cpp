// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/path.hpp"

#include "toolchain/validation/test.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Toolchain::Validation;

static_assert(!__is_constructible(Filesystem::View::Path, View::Bytes));

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

static Harness SystemPathView = {.name = "System::Filesystem::View::Path"};

VALIDATION_TEST(SystemPathView, native) {

  U8 storage[1024];
  const auto inspect = [&](Filesystem::View::Path path) {
    const auto location = path.get_view();
    EXPECT_EQ(location.get_data(), storage);
    EXPECT_EQ(path.get_native(), Data::cast<const char>(storage));
    constexpr auto expected = "🐡.txt\0"_view;
    EXPECT_EQ(location.slice(location.get_size() - expected.get_size()), expected);
    EXPECT_EQ(path.get_name(), "🐡.txt"_view);
    EXPECT_EQ(path.get_extension(), "txt"_view);

    Filesystem::Path<> copy(path);
    EXPECT_EQ(copy.get_view().get_view(), location);
    EXPECT_EQ(copy.get_view(), path);
  };

  const auto missing = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[root]:/folder/🐡.txt"_view, Access::Bytes(storage))
      .visit(inspect, missing);
}

#endif
