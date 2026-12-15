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
  const auto missing = [&] { EXPECT(false); };

  output.clear();
  EXPECT_EQ(bytes.get_capacity(), Count(0));

  const auto first = [](Access::Bytes selected) { selected.get_data()[0] = 7; };

  output.resize(1).visit(first, missing);

  const auto grown = [&](Access::Bytes selected) {
    EXPECT_EQ(selected.get_size(), Count(2));
    EXPECT_EQ(selected.get_data(), bytes.get_view().get_data());
    EXPECT_EQ(selected.get_view()[0], U8(7));
    EXPECT_EQ(selected.get_view()[1], U8(0));
  };

  output.resize(2).visit(grown, missing);
  EXPECT_EQ(output.get_size(), Count(2));

  const auto empty = [&](Access::Bytes selected) {
    EXPECT(selected.is_empty());
    EXPECT(selected.get_data() != nullptr);
    EXPECT(bytes.get_capacity() > 0);
  };

  const Count capacity = bytes.get_capacity();
  output.clear();
  EXPECT_EQ(bytes.get_capacity(), capacity);
  output.forgetful_resize(0).visit(empty, missing);
  EXPECT_EQ(output.get_size(), Count(0));
}

VALIDATION_TEST(Resizable, vector) {
  Thread::Vector<U32> values;
  const Container::Resizable<Access::Vector<U32>> output = values;
  const auto missing = [&] { EXPECT(false); };

  const auto populate = [&](Access::Vector<U32>& storage) {
    ASSERT_EQ(storage.get_size(), Count(2));
    storage.get_data()[0] = 21;
    storage.get_data()[1] = 42;
  };

  output.forgetful_resize(2).visit(populate, missing);

  const auto retained = [&](Access::Vector<U32>& storage) {
    ASSERT_EQ(storage.get_size(), Count(1));
    EXPECT_EQ(values.get_size(), Count(1));
    EXPECT_EQ(storage.get_data(), values.get_access().get_data());
    EXPECT_EQ(storage.get_data()[0], U32(21));
  };

  output.resize(1).visit(retained, missing);

  const Count capacity = values.get_capacity();
  output.clear();
  EXPECT_EQ(output.get_size(), Count(0));
  EXPECT_EQ(values.get_capacity(), capacity);
}
