// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/memory/container/resizable.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/memory/thread/vector.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Toolchain::Validation;

static_assert(__is_convertible(Global::Bytes&, Container::Resizable<Access::Bytes>));
static_assert(__is_convertible(Thread::Bytes&, Container::Resizable<Access::Bytes>));
static_assert(!__is_convertible(const Global::Bytes&, Container::Resizable<Access::Bytes>));
static_assert(!__is_convertible(Global::Bytes&&, Container::Resizable<Access::Bytes>));
static_assert(!__is_convertible(Thread::Vector<U8>&, Container::Resizable<Access::Bytes>));
static_assert(__is_convertible(Thread::Vector<U8>&, Container::Resizable<Access::Vector<U8>>));

static Harness Resizable = {.name = "Memory::Container::Resizable"};

VALIDATION_TEST(Resizable, bytes) {
  Global::Bytes bytes;
  const Container::Resizable<Access::Bytes> output = bytes;
  auto first = output.resize(1);
  first.get_data()[0] = 7;

  const auto grown = output.resize(2);
  EXPECT_EQ(grown.get_size(), Count(2));
  EXPECT_EQ(grown.get_data(), bytes.get_access().get_data());
  EXPECT_EQ(grown.get_view()[0], U8(7));
  EXPECT_EQ(grown.get_view()[1], U8(0));
}

VALIDATION_TEST(Resizable, vector) {
  Thread::Vector<U32> values;
  const Container::Resizable<Access::Vector<U32>> output = values;
  auto storage = output.forgetful_resize(2);
  ASSERT_EQ(storage.get_size(), Count(2));
  storage.get_data()[0] = 21;
  storage.get_data()[1] = 42;

  auto retained = output.resize(1);
  EXPECT_EQ(retained.get_size(), Count(1));
  EXPECT_EQ(values.get_size(), Count(1));
  EXPECT_EQ(retained.get_data(), values.get_access().get_data());
  EXPECT_EQ(retained.get_data()[0], U32(21));
}
