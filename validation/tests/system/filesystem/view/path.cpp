// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/view/path.hpp"

#include "toolchain/validation/test.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Toolchain::Validation;

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

static Harness SystemPathView = {.name = "System::Filesystem::View::Path"};

VALIDATION_TEST(SystemPathView, native) {

#ifdef TOOLCHAIN_WINDOWS

  const U8 native[] = "\\\\?\\C:\\folder\\🐡.txt";

#else

  const U8 native[] = "/folder/🐡.txt";

#endif

  const View::Bytes bytes(native[0], sizeof(native) - 1);
  const perimortem_filesystem_view_path record(bytes);
  const Filesystem::View::Path path(record);
  const auto location = path.get_native().get_view();
  EXPECT_EQ(location.get_data(), bytes.get_data());
  EXPECT_EQ(location.get_size(), bytes.get_size());
  EXPECT_EQ(location.get_data()[location.get_size()], U8(0));
  EXPECT_EQ(path.get_name(), "🐡.txt"_view);
  EXPECT_EQ(path.get_extension(), "txt"_view);
  EXPECT_EQ(path.get_abi().native.size, bytes.get_size());
  EXPECT_EQ(path, Filesystem::View::Path(record));
}

#endif
