// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/path.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/serialization/encodings/utf8.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Serialization;
using namespace Toolchain::Validation;

static_assert(!__is_constructible(Filesystem::Path));
static_assert(!__is_trivially_copyable(Filesystem::Path));
static Harness SystemPath = {.name = "System::Filesystem::Path"};

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

VALIDATION_TEST(SystemPath, anchors) {
  const View::Bytes inputs[] = {
    "[root]:/"_view, "[temp]:/cache"_view, "[home]:/settings"_view,
    "[work]:/source"_view, "[exec]:/resources"_view};

  const auto inspect = [&](const Filesystem::Path& path) {
    const auto native = path.get_native().get_view();
    EXPECT_NOT(native.is_empty());
    EXPECT(Encodings::Utf8::decode(native));
    EXPECT_EQ(native.get_data()[native.get_size()], U8(0));
  };

  const auto invalid = [&] { EXPECT(False); };
  for (const auto input : inputs) {
    Filesystem::Path::decode(input).visit(inspect, invalid);
  }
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
    EXPECT_NOT(Filesystem::Path::decode(input));
  }

#ifdef TOOLCHAIN_WINDOWS

  EXPECT_NOT(Filesystem::Path::decode("C:relative"_view));
  EXPECT_NOT(Filesystem::Path::decode("C:/absolute"_view));
  EXPECT_NOT(Filesystem::Path::decode("//server"_view));
  EXPECT_NOT(Filesystem::Path::decode("//server/"_view));
  EXPECT_NOT(Filesystem::Path::decode("//server/share/file"_view));
  EXPECT_NOT(Filesystem::Path::decode("\\\\?\\UNC\\server\\share"_view));

#endif
}

VALIDATION_TEST(SystemPath, native) {
  const auto inspect = [&](const Filesystem::Path& path) {
    const auto native = path.get_native().get_view();
    EXPECT_EQ(path.get_native().get_view().get_data(), native.get_data());
    EXPECT_EQ(path.get_name(), "\xCE\xBB-\xF0\x9F\x90\xA1"_view);

    U8 storage[256];
    const auto round_trip = [&](View::Bytes encoded) {
      const auto check = [&](const Filesystem::Path& decoded) {
        EXPECT_EQ(decoded, path);
      };

      const auto missing = [&] { EXPECT(False); };
      Filesystem::Path::decode(encoded).visit(check, missing);
    };

    const auto invalid = [&] { EXPECT(False); };
    path.encode(Access::Bytes(storage)).visit(round_trip, invalid);

    U8 insufficient[7] = {1, 1, 1, 1, 1, 1, 1};
    EXPECT_NOT(path.encode(Access::Bytes(insufficient)));
    for (const U8 byte : insufficient) {
      EXPECT_EQ(byte, U8(1));
    }

#ifdef TOOLCHAIN_WINDOWS

    EXPECT_EQ(native.slice(0, 4), "\\\\?\\"_view);
    for (Count index = 0; index < native.get_size(); ++index) {
      EXPECT(native[index] != '/');
    }

#else

    EXPECT_EQ(native[0], U8('/'));

#endif
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode("[work]:/validation/\xCE\xBB-\xF0\x9F\x90\xA1"_view)
      .visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, separators) {
  const auto invalid = [&] { EXPECT(False); };
  const auto inspect = [&](const Filesystem::Path& expected) {
    const auto compare = [&](Filesystem::Path& path) {
      EXPECT_EQ(path, expected);
      EXPECT_EQ(path.get_name(), "two"_view);
      EXPECT_EQ(path.get_parent().get_name(), "one"_view);

      U8 storage[1024];
      const auto check_encoding = [&](View::Bytes encoded) {
        for (Count index = 0; index < encoded.get_size(); ++index) {
          EXPECT(encoded[index] != '\\');
        }

        const auto round_trip = [&](const Filesystem::Path& decoded) {
          EXPECT_EQ(decoded, path);
        };

        Filesystem::Path::decode(encoded).visit(round_trip, invalid);
      };

      path.encode(Access::Bytes(storage)).visit(check_encoding, invalid);
    };

    Filesystem::Path::decode("[work]:\\one/two\\"_view).visit(compare, invalid);
    Filesystem::Path::decode("[work]:/one\\two///"_view)
        .visit(compare, invalid);
  };

  Filesystem::Path::decode("[work]:/one/two"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, ownership) {
  Storage::Option<Filesystem::Path> retained;
  {
    Thread::Bytes input("[work]:/source/main.cpp"_view);
    retained = Filesystem::Path::decode(input.get_view());
    input.set('!');
  }

  const auto inspect = [&](const Filesystem::Path& path) {
    Filesystem::Path copied(path);
    EXPECT(
        copied.get_native().get_view().get_data() !=
        path.get_native().get_view().get_data());

    Filesystem::Path moved(Data::take(copied));
    EXPECT_EQ(moved.get_name(), "main.cpp"_view);
    EXPECT_EQ(moved, path);
  };

  const auto invalid = [&] { EXPECT(False); };
  retained.visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, encode) {
  const View::Bytes prefixes[] = {
    "[temp]:/"_view, "[home]:/"_view, "[work]:/"_view, "[exec]:/"_view,
    "[root]:/"_view};

  const auto invalid = [&] { EXPECT(False); };
  const auto inspect = [&](const Filesystem::Path& path) {
    U8 storage[1024];
    const auto verify = [&](View::Bytes encoded) {
      const auto native = path.get_native().get_view();
      Count longest = 0;
      View::Bytes expected;
      for (const auto prefix : prefixes) {
        const auto compare = [&](const Filesystem::Path& root) {
          const auto base = root.get_native().get_view();
          const Count size = base.get_size();
          const Count native_size = native.get_size();
          if (size <= longest || size > native_size) {
            return;
          }

          if (native.slice(0, size) != base) {
            return;
          }

          longest = size;
          expected = prefix;
        };

        Filesystem::Path::decode(prefix).visit(compare, invalid);
      }

      EXPECT_EQ(encoded.slice(0, 8), expected);
      EXPECT_EQ(encoded.get_data(), storage);

      const auto round_trip = [&](const Filesystem::Path& decoded) {
        EXPECT_EQ(decoded, path);
      };

      Filesystem::Path::decode(encoded).visit(round_trip, invalid);

      const Count size = encoded.get_size();
      storage[size] = 0xA5;
      EXPECT(path.encode(Access::Bytes(storage, size)));
      EXPECT_EQ(storage[size], U8(0xA5));
    };

    path.encode(Access::Bytes(storage)).visit(verify, invalid);
    EXPECT_NOT(path.encode({}));
  };

  for (const auto prefix : prefixes) {
    Filesystem::Path::decode(prefix).visit(inspect, invalid);
  }
}

VALIDATION_TEST(SystemPath, parent) {
  const auto inspect = [&](const Filesystem::Path& path) {
    EXPECT_EQ(path.get_name(), "main.ttx"_view);
    EXPECT_EQ(path.get_extension(), "ttx"_view);

    const auto parent = path.get_parent();
    const auto grandparent = parent.get_parent();
    EXPECT_EQ(parent.get_name(), "source"_view);
    EXPECT_EQ(grandparent.get_name(), "unit"_view);
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode("[work]:/unit/source/main.ttx"_view)
      .visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, name) {
  const View::Bytes inputs[] = {
    "[work]:/folder/my_dir/"_view,
    "[work]:/folder/my_dir///"_view,
    "[root]:/folder/my_dir/"_view,
  };

  const auto inspect = [&](const Filesystem::Path& path) {
    EXPECT_EQ(path.get_name(), "my_dir"_view);
  };

  const auto invalid = [&] { EXPECT(False); };
  for (const auto input : inputs) {
    Filesystem::Path::decode(input).visit(inspect, invalid);
  }
}

VALIDATION_TEST(SystemPath, append) {
  const View::Bytes inputs[] = {
    "one/\xCE\xBB-\xF0\x9F\x90\xA1/"_view,
    "/one/\xCE\xBB-\xF0\x9F\x90\xA1/"_view,
    "//one/\xCE\xBB-\xF0\x9F\x90\xA1///"_view,

    "\\one\\\xCE\xBB-\xF0\x9F\x90\xA1\\"_view,
  };

  const auto inspect = [&](Filesystem::Path& path) {
    const auto original = path;
    for (const auto input : inputs) {
      auto copy = path;
      ASSERT(copy.append(input));

      const auto parent = copy.get_parent();
      EXPECT_EQ(copy.get_name(), "\xCE\xBB-\xF0\x9F\x90\xA1"_view);
      EXPECT_EQ(parent.get_name(), "one"_view);
      EXPECT_EQ(parent.get_parent(), path);
      EXPECT_EQ(path, original);
    }

    const auto* storage = path.get_native().get_view().get_data();
    EXPECT(path.append({}));
    EXPECT(path.append("///"_view));
    EXPECT_EQ(path, original);
    EXPECT_EQ(path.get_native().get_view().get_data(), storage);
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode("[work]:/source"_view).visit(inspect, invalid);
  Filesystem::Path::decode("[root]:/"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, detach) {
  const auto inspect = [&](const Filesystem::Path& path) {
    auto selected = path;
    const auto* storage = selected.get_native().get_view().get_data();
    selected.detach(0);
    EXPECT_EQ(selected, path);

    auto sequential = path;
    sequential.detach(1);
    sequential.detach(1);
    selected.detach(2);
    EXPECT_EQ(selected, sequential);

    selected.detach(Count(-1));

    const auto root = selected;
    EXPECT(selected.get_name().is_empty());
    selected.detach(Count(-1));
    EXPECT_EQ(selected, root);
    EXPECT_EQ(selected.get_native().get_view().get_data(), storage);

    ASSERT(selected.append("again"_view));
    EXPECT_EQ(selected.get_name(), "again"_view);
    EXPECT_EQ(selected.get_native().get_view().get_data(), storage);
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode("[work]:/one/two"_view).visit(inspect, invalid);
  Filesystem::Path::decode("[root]:/one/two"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, rejected) {
  const View::Bytes inputs[] = {"."_view,           ".."_view,
                                "one/../two"_view,  "one//two"_view,
                                "/../escape/"_view, "one\0two"_view,
                                "\xFF"_view,        "\xED\xA0\x80"_view,
                                "file:stream"_view, "one\\..\\two"_view,
                                "one/\\two"_view,   "C:/absolute"_view};

  const auto inspect = [&](Filesystem::Path& path) {
    const auto original = path;
    const auto* storage = path.get_native().get_view().get_data();
    for (const auto input : inputs) {
      EXPECT_NOT(path.append(input));
      EXPECT_EQ(path, original);
      EXPECT_EQ(path.get_native().get_view().get_data(), storage);
    }

#ifdef TOOLCHAIN_WINDOWS

    EXPECT_NOT(path.append("C:/absolute"_view));
    EXPECT_EQ(path, original);

#endif
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode("[work]:/source"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, alias) {
  Thread::Bytes input("[root]:/"_view);
  input.append('a', 80);

  const auto inspect = [&](Filesystem::Path& path) {
    Thread::Bytes name(path.get_name());
    ASSERT(path.append(path.get_name()));

    const auto parent = path.get_parent();
    EXPECT_EQ(path.get_name(), name.get_view());
    EXPECT_EQ(parent.get_name(), name.get_view());
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode(input.get_view()).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, capacity) {
  const auto inspect = [&](Filesystem::Path& path) {
    const auto* storage = path.get_native().get_view().get_data();
    ASSERT(path.append("b"_view));
    EXPECT_EQ(path.get_name(), "b"_view);
    EXPECT_EQ(path.get_native().get_view().get_data(), storage);
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode("[root]:/a"_view).visit(inspect, invalid);
}

#ifdef TOOLCHAIN_WINDOWS

VALIDATION_TEST(SystemPath, long_paths) {
  Thread::Bytes input("[root]:/"_view);
  input.append('a', 247 - input.get_size());

  const auto invalid = [&] { EXPECT(False); };

  const auto inspect = [&](Filesystem::Path& path) {
    const auto original = path;
    EXPECT_EQ(path.get_native().get_view().slice(0, 4), "\\\\?\\"_view);
    ASSERT(path.append("b"_view));
    EXPECT_EQ(path.get_native().get_view().slice(0, 4), "\\\\?\\"_view);
    EXPECT_EQ(path.get_parent(), original);

    U8 encoded_storage[512];
    const auto round_trip = [&](View::Bytes encoded) {
      const auto verify = [&](const Filesystem::Path& decoded) {
        EXPECT_EQ(decoded, path);
      };

      Filesystem::Path::decode(encoded).visit(verify, invalid);
    };

    path.encode(Access::Bytes(encoded_storage)).visit(round_trip, invalid);

    const auto* storage = path.get_native().get_view().get_data();
    path.detach(1);
    EXPECT_EQ(path, original);
    EXPECT_EQ(path.get_native().get_view().get_data(), storage);
  };

  Filesystem::Path::decode(input.get_view()).visit(inspect, invalid);

  Thread::Bytes unicode("[root]:/"_view);
  for (Count index = 0; index < 100; ++index) {
    unicode.concat("\xF0\x9F\x90\xA1"_view);
  }

  const auto inspect_unicode = [&](const Filesystem::Path& path) {
    EXPECT_EQ(path.get_native().get_view().slice(0, 4), "\\\\?\\"_view);
  };

  Filesystem::Path::decode(unicode.get_view()).visit(inspect_unicode, invalid);
}

#endif

VALIDATION_TEST(SystemPath, root) {
  const auto inspect = [&](const Filesystem::Path& path) {
    auto current = path;
    Bool reached = False;
    for (Count step = 0; step < path.get_native().get_view().get_size();
         ++step) {
      auto parent = current.get_parent();
      if (parent == current) {
        reached = True;
        break;
      }

      current = Data::take(parent);
    }

    EXPECT(reached);
    EXPECT(current.get_name().is_empty());
    EXPECT_EQ(current.get_parent(), current);
  };

  const auto invalid = [&] { EXPECT(False); };
  Filesystem::Path::decode("[work]:/one/two"_view).visit(inspect, invalid);
  Filesystem::Path::decode("[root]:/one/two"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, extensions) {
  const View::Bytes inputs[] = {
    "[work]:/.main"_view, "[work]:/main."_view, "[work]:/archive.tar.gz"_view};

  const View::Bytes expected[] = {{}, {}, "gz"_view};
  const auto invalid = [&] { EXPECT(False); };
  for (Count index = 0; index < 3; ++index) {
    const auto inspect = [&](const Filesystem::Path& path) {
      EXPECT_EQ(path.get_extension(), expected[index]);
    };

    Filesystem::Path::decode(inputs[index]).visit(inspect, invalid);
  }
}

#else

VALIDATION_TEST(SystemPath, unsupported) {
  EXPECT_NOT(Filesystem::Path::decode("[work]:/"_view));
}

#endif
