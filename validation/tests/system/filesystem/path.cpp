// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/path.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/memory/managed/vector.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"
#include "validation/tests/system/filesystem/path_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Serialization;
using namespace Toolchain::Validation;

static_assert(!__is_constructible(Filesystem::Path<>));
static_assert(!__is_trivially_copyable(Filesystem::Path<>));
static Harness SystemPath = {.name = "System::Filesystem::Path"};

static_assert(!__is_constructible(Filesystem::Path<Managed::Bytes>));
static_assert(!__is_constructible(Filesystem::View::Path));
static_assert(__is_convertible_to(const Filesystem::Path<>&, Filesystem::View::Path));
static_assert(!__is_convertible_to(const Filesystem::Path<>&, View::Bytes));
static_assert(!__is_convertible_to(Filesystem::View::Path, View::Bytes));
static_assert(sizeof(Filesystem::Path<Managed::Bytes>) == sizeof(Managed::Bytes));
static_assert(sizeof(Filesystem::Path<>) == sizeof(Global::Bytes));

template <typename path_type>
static constexpr auto has_default_decode() -> Bool {
  return requires(View::Bytes source) { path_type::decode(source); };
}

static_assert(has_default_decode<Filesystem::Path<>>());
static_assert(!has_default_decode<Filesystem::Path<Managed::Bytes>>());

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

VALIDATION_TEST(SystemPath, c_abi) {
  const auto inspect = [&](const Filesystem::Path<>& path) {
    const auto native = path.get_view().get_view();
    const perimortem_filesystem_view_path record(
        perimortem_view_bytes(native.get_data(), native.get_size()));
    EXPECT_EQ(perimortem_validation_path_c(record), U32(0));
  };

  const auto missing = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[work]:/folder/🐡.txt"_view).visit(inspect, missing);
}

VALIDATION_TEST(SystemPath, c_owners) {
  Allocator::Arena arena;
  void* storage = &arena;
  auto* record = Data::cast<perimortem_arena>(storage);
  EXPECT_EQ(perimortem_validation_path_owners(record), U32(0));
}

VALIDATION_TEST(SystemPath, storage) {
  Storage::Option<Filesystem::Path<>> retained;
  {
    Thread::Bytes input("[work]:/folder"_view);
    Thread::Bytes suffix("file.cpp"_view);
    retained = Filesystem::Path<>::decode(input.get_view());

    const auto append = [&](Filesystem::Path<>& path) -> Bool {
      return path.append(suffix.get_view());
    };

    const auto missing = [] { return False; };

    ASSERT(retained.visit(append, missing));
    input.set('!');
    suffix.set('!');
  }

  const auto inspect = [&](const Filesystem::Path<>& source) {
    EXPECT_EQ(source.get_view().get_name(), "file.cpp"_view);

    auto copied = source;
    EXPECT(copied.get_view().get_view().get_data() != source.get_view().get_view().get_data());

    Filesystem::Path<> moved(Data::take(copied));
    EXPECT_EQ(moved, source);

    copied = source;
    EXPECT_EQ(copied, source);

    Filesystem::Path<Thread::Bytes> threaded(source);
    EXPECT_EQ(threaded, source);

    Allocator::Arena arena;
    Filesystem::Path<Managed::Bytes> managed(source, arena);
    EXPECT_EQ(&managed.get_arena(), &arena);

    const Filesystem::View::Path view = managed;
    EXPECT_EQ(view.get_view().get_data(), managed.get_view().get_view().get_data());
    EXPECT_EQ(view.get_name(), source.get_view().get_name());

    Filesystem::Path<> independent(managed);
    arena.reset();
    EXPECT_EQ(independent, source);
  };

  const auto missing = [&] { EXPECT(False); };

  retained.visit(inspect, missing);
}

VALIDATION_TEST(SystemPath, capacity) {
  constexpr auto input = "[root]:/file.cpp"_view;
  constexpr auto suffix = "directory-with-a-name-longer-than-thirty-two-bytes"_view;
  constexpr Count capacity = 256;
  Allocator::Arena arena;

  const auto inspect = [&](auto& path) {
    const auto address = Data::bit_cast<CppSize>(path.get_view().get_view().get_data());
    EXPECT_EQ(path.get_view().get_name(), "file.cpp"_view);
    ASSERT(path.append(suffix));
    EXPECT_EQ(path.get_view().get_name(), suffix);
    EXPECT_EQ(Data::bit_cast<CppSize>(path.get_view().get_view().get_data()), address);
  };

  const auto missing = [&] { EXPECT(False); };

  Filesystem::Path<>::decode(input, capacity).visit(inspect, missing);
  Filesystem::Path<Thread::Bytes>::decode(input, capacity).visit(inspect, missing);
  Filesystem::Path<Managed::Bytes>::decode(input, arena, capacity).visit(inspect, missing);
}

VALIDATION_TEST(SystemPath, arenas) {
  Allocator::Arena source_arena;
  Allocator::Arena destination_arena;
  Managed::Vector<Filesystem::Path<Managed::Bytes>> paths(destination_arena);

  const auto retain = [&](const Filesystem::Path<Managed::Bytes>& source) {
    auto copy = source;
    EXPECT_EQ(&copy.get_arena(), &source_arena);
    EXPECT(copy.append("child"_view));
    EXPECT_EQ(source.get_view().get_name(), "original"_view);

    Filesystem::Path<Managed::Bytes> destination(destination_arena, source);
    destination = copy;
    EXPECT_EQ(&destination.get_arena(), &destination_arena);
    EXPECT_EQ(destination, copy);
    paths.insert(source);
    EXPECT_EQ(&paths.get_view().get_data()[0].get_arena(), &destination_arena);
    paths.insert(Data::take(destination));
  };

  const auto missing = [&] { EXPECT(False); };

  Filesystem::Path<Managed::Bytes>::decode("[work]:/original"_view, source_arena)
      .visit(retain, missing);
  source_arena.reset();
  ASSERT_EQ(paths.get_size(), Count(2));
  EXPECT_EQ(paths.get_view().get_data()[0].get_view().get_name(), "original"_view);
  EXPECT_EQ(paths.get_view().get_data()[1].get_view().get_name(), "child"_view);
}

VALIDATION_TEST(SystemPath, invalid) {
  const View::Bytes inputs[] = {
    {},
    "work/source"_view,
    "[data]:/file"_view,
    "[work]:file"_view,
    "[work]:/a//b"_view,
    "[work]:/."_view,
    "[work]:/.."_view,
    "[work]:/a/../b"_view,
    "[work]:/file:stream"_view,
    "[work]:\\file::$DATA"_view,
    "[work]:/a\\..\\b"_view,
    "[work]:\\a/\\b"_view,
    "[work]:/a\0b"_view,
    "[work]:/\xC0\xAF"_view,
    "[work]:/\xED\xA0\x80"_view,
    "[work]:/\xF0\x9F\x90"_view,
    "/absolute"_view};

  for (const auto input : inputs) {
    EXPECT_NOT(Filesystem::Path<>::decode(input));
  }

#ifdef TOOLCHAIN_WINDOWS

  EXPECT_NOT(Filesystem::Path<>::decode("C:relative"_view));
  EXPECT_NOT(Filesystem::Path<>::decode("C:/absolute"_view));
  EXPECT_NOT(Filesystem::Path<>::decode("//server"_view));
  EXPECT_NOT(Filesystem::Path<>::decode("//server/"_view));
  EXPECT_NOT(Filesystem::Path<>::decode("//server/share/file"_view));
  EXPECT_NOT(Filesystem::Path<>::decode("\\\\?\\UNC\\server\\share"_view));

#endif
}

VALIDATION_TEST(SystemPath, separators) {
  const auto invalid = [&] { EXPECT(False); };

  const auto inspect = [&](const Filesystem::Path<>& expected) {
    const auto compare = [&](Filesystem::Path<>& path) {
      EXPECT_EQ(path, expected);
      EXPECT_EQ(path.get_view().get_name(), "two"_view);

      auto parent = path;
      parent.detach(1);
      EXPECT_EQ(parent.get_view().get_name(), "one"_view);

      U8 storage[1024];
      const auto check_encoding = [&](View::Bytes encoded) {
        for (Count index = 0; index < encoded.get_size(); ++index) {
          EXPECT(encoded[index] != '\\');
        }

        const auto round_trip = [&](const Filesystem::Path<>& decoded) {
          EXPECT_EQ(decoded, path);
        };

        Filesystem::Path<>::decode(encoded).visit(round_trip, invalid);
      };

      path.get_view().encode(Access::Bytes(storage)).visit(check_encoding, invalid);
    };

    Filesystem::Path<>::decode("[work]:\\one/two\\"_view).visit(compare, invalid);
    Filesystem::Path<>::decode("[work]:/one\\two///"_view).visit(compare, invalid);
  };

  Filesystem::Path<>::decode("[work]:/one/two"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, encode) {
  const View::Bytes prefixes[] = {
    "[temp]:/"_view, "[home]:/"_view, "[work]:/"_view, "[exec]:/"_view, "[root]:/"_view};

  const auto missing = [&] { EXPECT(False); };

  const auto inspect = [&](Filesystem::Path<>& path) {
    const auto native = path.get_view().get_view();
    EXPECT(Encodings::Utf8::decode(native));
    EXPECT_EQ(native[native.get_size() - 1], U8(0));

#ifdef TOOLCHAIN_WINDOWS

    EXPECT_EQ(native.slice(0, 4), "\\\\?\\"_view);

#else

    EXPECT_EQ(native[0], U8('/'));

#endif

    ASSERT(path.append("folder/\xf0\x9f\x90\xa1.txt"_view));

    const auto view = path.get_view();
    const Count size = view.calculate_encode_size();
    U8 storage[1024];
    ASSERT(size > 0 && size < sizeof(storage));
    const auto check = [&](View::Bytes encoded) {
      EXPECT_EQ(encoded.get_data(), storage);
      EXPECT_EQ(encoded.get_size(), size);
      for (Count index = 0; index < encoded.get_size(); ++index) {
        EXPECT(encoded[index] != '\\');
      }

      const auto compare = [&](const Filesystem::Path<>& decoded) { EXPECT_EQ(decoded, path); };

      Filesystem::Path<>::decode(encoded).visit(compare, missing);
    };

    storage[size - 1] = 0xa5;
    storage[size] = 0xa5;
    EXPECT_NOT(view.encode(Access::Bytes(storage, size - 1)));
    EXPECT_EQ(storage[size - 1], U8(0xa5));
    view.encode(Access::Bytes(storage, size)).visit(check, missing);
    EXPECT_EQ(storage[size], U8(0xa5));

    U8 small[7] = {1, 1, 1, 1, 1, 1, 1};

    EXPECT_NOT(path.get_view().encode(Access::Bytes(small)));
    for (const U8 byte : small) {
      EXPECT_EQ(byte, U8(1));
    }

    EXPECT_NOT(path.get_view().encode({}));
  };

  for (const auto prefix : prefixes) {
    Filesystem::Path<>::decode(prefix).visit(inspect, missing);
  }

  // A sibling whose name starts with an anchor's final component must not be encoded beneath that
  // anchor merely because its bytes share a prefix.
  const auto boundary = [&](const Filesystem::Path<>& temporary) {
    if (temporary.get_view().get_name().is_empty()) {
      return;
    }

    Thread::Bytes name(temporary.get_view().get_name());
    name.concat("-sibling"_view);

    auto sibling = temporary;
    sibling.detach(1);
    ASSERT(sibling.append(name.get_view()));

    U8 output[1024];
    const auto check = [&](View::Bytes encoded) { EXPECT(encoded.slice(0, 8) != "[temp]:/"_view); };

    sibling.get_view().encode(Access::Bytes(output)).visit(check, missing);
  };

  Filesystem::Path<>::decode("[temp]:/"_view).visit(boundary, missing);
}

VALIDATION_TEST(SystemPath, append) {
  const View::Bytes inputs[] = {
    "one/\xCE\xBB-\xF0\x9F\x90\xA1/"_view,
    "/one/\xCE\xBB-\xF0\x9F\x90\xA1/"_view,
    "//one/\xCE\xBB-\xF0\x9F\x90\xA1///"_view,

    "\\one\\\xCE\xBB-\xF0\x9F\x90\xA1\\"_view,
  };

  const auto inspect = [&](Filesystem::Path<>& path) {
    const auto original = path;
    for (const auto input : inputs) {
      auto copy = path;
      ASSERT(copy.append(input));

      auto parent = copy;
      parent.detach(1);
      EXPECT_EQ(copy.get_view().get_name(), "\xCE\xBB-\xF0\x9F\x90\xA1"_view);
      EXPECT_EQ(parent.get_view().get_name(), "one"_view);

      auto grandparent = parent;
      grandparent.detach(1);
      EXPECT_EQ(grandparent, path);
      EXPECT_EQ(path, original);
    }

    const auto* storage = path.get_view().get_view().get_data();
    EXPECT(path.append({}));
    EXPECT(path.append("///"_view));
    EXPECT_EQ(path, original);
    EXPECT_EQ(path.get_view().get_view().get_data(), storage);
  };

  const auto invalid = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[work]:/source"_view).visit(inspect, invalid);
  Filesystem::Path<>::decode("[root]:/"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, detach) {
  const auto inspect = [&](const Filesystem::Path<>& path) {
    auto selected = path;
    const auto* storage = selected.get_view().get_view().get_data();
    selected.detach(0);
    EXPECT_EQ(selected, path);

    auto sequential = path;
    sequential.detach(1);
    sequential.detach(1);
    selected.detach(2);
    EXPECT_EQ(selected, sequential);

    selected.detach(Count(-1));

    const auto root = selected;
    EXPECT(selected.get_view().get_name().is_empty());
    selected.detach(Count(-1));
    EXPECT_EQ(selected, root);
    selected.detach(1);
    EXPECT_EQ(selected, root);
    EXPECT_EQ(selected.get_view().get_view().get_data(), storage);

    ASSERT(selected.append("again"_view));
    EXPECT_EQ(selected.get_view().get_name(), "again"_view);
    EXPECT_EQ(selected.get_view().get_view().get_data(), storage);
  };

  const auto invalid = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[work]:/one/two"_view).visit(inspect, invalid);
  Filesystem::Path<>::decode("[root]:/one/two"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, rejected) {
  const View::Bytes inputs[] = {
    "."_view,           ".."_view,           "one/../two"_view, "one//two"_view,
    "/../escape/"_view, "one\0two"_view,     "\xFF"_view,       "\xED\xA0\x80"_view,
    "file:stream"_view, "one\\..\\two"_view, "one/\\two"_view,  "C:/absolute"_view};

  const auto inspect = [&](Filesystem::Path<>& path) {
    const auto original = path;
    const auto* storage = path.get_view().get_view().get_data();
    for (const auto input : inputs) {
      EXPECT_NOT(path.append(input));
      EXPECT_EQ(path, original);
      EXPECT_EQ(path.get_view().get_view().get_data(), storage);
    }
  };

  const auto invalid = [&] { EXPECT(False); };

  Filesystem::Path<>::decode("[work]:/source"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, alias) {
  Thread::Bytes input("[root]:/"_view);
  input.append('a', 80);

  const auto inspect = [&](Filesystem::Path<>& path) {
    Thread::Bytes name(path.get_view().get_name());
    ASSERT(path.append(path.get_view().get_name()));

    auto parent = path;
    parent.detach(1);
    EXPECT_EQ(path.get_view().get_name(), name.get_view());
    EXPECT_EQ(parent.get_view().get_name(), name.get_view());
  };

  const auto invalid = [&] { EXPECT(False); };

  Filesystem::Path<>::decode(input.get_view()).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, extensions) {
  const View::Bytes inputs[] = {
    "[work]:/.main"_view, "[work]:/main."_view, "[work]:/archive.tar.gz"_view,
    "[work]:/archive.tar."_view};

  const View::Bytes expected[] = {{}, {}, "gz"_view, {}};

  const auto invalid = [&] { EXPECT(False); };

  for (Count index = 0; index < Data::array_size(inputs); ++index) {
    const auto inspect = [&](const Filesystem::Path<>& path) {
      EXPECT_EQ(path.get_view().get_extension(), expected[index]);
    };

    Filesystem::Path<>::decode(inputs[index]).visit(inspect, invalid);
  }
}

#else

VALIDATION_TEST(SystemPath, unsupported) {
  EXPECT_NOT(Filesystem::Path<>::decode("[work]:/"_view));

  constexpr auto source = "[work]:/"_view;
  const perimortem_view_bytes input(source.get_data(), source.get_size());
  U8 storage[] = {7};

  const perimortem_access_bytes destination(storage, sizeof(storage));
  const auto decoded = perimortem_filesystem_path_static_decode(input, destination);
  EXPECT_EQ(decoded.native.size, Count(0));
  EXPECT_EQ(storage[0], U8(7));

  perimortem_filesystem_path_global global;
  perimortem_filesystem_path_thread thread;
  perimortem_filesystem_path_managed managed;
  Allocator::Arena arena;
  void* arena_address = &arena;
  auto* arena_record = Data::cast<perimortem_arena>(arena_address);
  EXPECT_EQ(perimortem_filesystem_path_global_decode(input, &global), U8(0));
  EXPECT_EQ(perimortem_filesystem_path_thread_decode(input, &thread), U8(0));
  EXPECT_EQ(perimortem_filesystem_path_managed_decode(input, arena_record, &managed), U8(0));
}

#endif
