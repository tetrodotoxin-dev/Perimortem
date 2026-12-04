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
using Path = Filesystem::Path;

static_assert(!__is_constructible(Path));
static_assert(!__is_trivially_copyable(Path));
static Harness SystemPath = {.name = "System::Filesystem::Path"};

#if defined(TOOLCHAIN_WINDOWS) || defined(TOOLCHAIN_LINUX)

VALIDATION_TEST(SystemPath, anchors) {
  const View::Bytes inputs[] = {
    "[root]:/"_view, "[temp]:/cache"_view, "[home]:/settings"_view,
    "[work]:/source"_view, "[exec]:/resources"_view};

  const auto inspect = [&](const Path& path) {
    const auto native = path.get_native().get_view();
    EXPECT_NOT(native.is_empty());
    EXPECT(Encodings::Utf8::decode(native));
    EXPECT_EQ(native.get_data()[native.get_size()], U8(0));
  };

  const auto invalid = [&] { EXPECT(False); };
  for (const auto input : inputs) {
    Path::decode(input).visit(inspect, invalid);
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
    "[work]:/a\0b"_view,
    "[work]:/\xC0\xAF"_view,
    "[work]:/\xED\xA0\x80"_view,
    "[work]:/\xF0\x9F\x90"_view};

  for (const auto input : inputs) {
    EXPECT_NOT(Path::decode(input));
  }

#ifdef TOOLCHAIN_WINDOWS

  EXPECT_NOT(Path::decode("C:relative"_view));
  EXPECT_NOT(Path::decode("//server"_view));
  EXPECT_NOT(Path::decode("//server/"_view));

#endif
}

VALIDATION_TEST(SystemPath, native) {
  const auto inspect = [&](const Path& path) {
    const auto native = path.get_native().get_view();
    EXPECT_EQ(path.get_native().get_view().get_data(), native.get_data());
    EXPECT_EQ(path.get_name(), "\xCE\xBB-\xF0\x9F\x90\xA1"_view);

    const auto round_trip = [&](const Path& decoded) {
      EXPECT_EQ(decoded, path);
    };

    const auto invalid = [&] { EXPECT(False); };
    Path::decode(native).visit(round_trip, invalid);

#ifdef TOOLCHAIN_WINDOWS

    EXPECT(native.slice(0, 4) != "\\\\?\\"_view);
    for (Count index = 0; index < native.get_size(); ++index) {
      EXPECT(native[index] != '/');
    }

#else

    EXPECT_EQ(native[0], U8('/'));

#endif
  };

  const auto invalid = [&] { EXPECT(False); };
  Path::decode("[work]:/validation/\xCE\xBB-\xF0\x9F\x90\xA1"_view)
      .visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, ownership) {
  Storage::Option<Path> retained;
  {
    Thread::Bytes input("[work]:/source/main.cpp"_view);
    retained = Path::decode(input.get_view());
    input.set('!');
  }

  const auto inspect = [&](const Path& path) {
    Path copied(path);
    EXPECT(
        copied.get_native().get_view().get_data() !=
        path.get_native().get_view().get_data());

    Path moved(Data::take(copied));
    EXPECT_EQ(moved.get_name(), "main.cpp"_view);
    EXPECT_EQ(moved, path);
  };

  const auto invalid = [&] { EXPECT(False); };
  retained.visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, parent) {
  const auto inspect = [&](const Path& path) {
    EXPECT_EQ(path.get_name(), "main.ttx"_view);
    EXPECT_EQ(path.get_extension(), "ttx"_view);

    const auto parent = path.get_parent();
    const auto grandparent = parent.get_parent();
    EXPECT_EQ(parent.get_name(), "source"_view);
    EXPECT_EQ(grandparent.get_name(), "unit"_view);
  };

  const auto invalid = [&] { EXPECT(False); };
  Path::decode("[work]:/unit/source/main.ttx"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, name) {
  const View::Bytes inputs[] = {
    "[work]:/folder/my_dir/"_view, "[work]:/folder/my_dir///"_view,

#ifdef TOOLCHAIN_WINDOWS

    "C:\\folder\\my_dir\\"_view,   "C:/folder/my_dir///"_view,
    "//server/share/my_dir/"_view,

#else

    "/folder/my_dir/"_view,

#endif
  };

  const auto inspect = [&](const Path& path) {
    EXPECT_EQ(path.get_name(), "my_dir"_view);
  };

  const auto invalid = [&] { EXPECT(False); };
  for (const auto input : inputs) {
    Path::decode(input).visit(inspect, invalid);
  }
}

VALIDATION_TEST(SystemPath, append) {
  const View::Bytes inputs[] = {
    "one/\xCE\xBB-\xF0\x9F\x90\xA1/"_view,
    "/one/\xCE\xBB-\xF0\x9F\x90\xA1/"_view,
    "//one/\xCE\xBB-\xF0\x9F\x90\xA1///"_view,

#ifdef TOOLCHAIN_WINDOWS

    "\\one\\\xCE\xBB-\xF0\x9F\x90\xA1\\"_view,

#endif
  };

  const auto inspect = [&](Path& path) {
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
  Path::decode("[work]:/source"_view).visit(inspect, invalid);
  Path::decode("[root]:/"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, rejected) {
  const View::Bytes inputs[] = {"."_view,           ".."_view,
                                "one/../two"_view,  "one//two"_view,
                                "/../escape/"_view, "one\0two"_view,
                                "\xFF"_view,        "\xED\xA0\x80"_view};

  const auto inspect = [&](Path& path) {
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
  Path::decode("[work]:/source"_view).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, alias) {
  Thread::Bytes input("[root]:/"_view);
  input.append('a', 80);

  const auto inspect = [&](Path& path) {
    Thread::Bytes name(path.get_name());
    ASSERT(path.append(path.get_name()));

    const auto parent = path.get_parent();
    EXPECT_EQ(path.get_name(), name.get_view());
    EXPECT_EQ(parent.get_name(), name.get_view());
  };

  const auto invalid = [&] { EXPECT(False); };
  Path::decode(input.get_view()).visit(inspect, invalid);
}

VALIDATION_TEST(SystemPath, capacity) {
  const auto inspect = [&](Path& path) {
    const auto* storage = path.get_native().get_view().get_data();
    ASSERT(path.append("b"_view));
    EXPECT_EQ(path.get_name(), "b"_view);
    EXPECT_EQ(path.get_native().get_view().get_data(), storage);
  };

  const auto invalid = [&] { EXPECT(False); };

#ifdef TOOLCHAIN_WINDOWS

  Path::decode("C:/a"_view).visit(inspect, invalid);

#else

  Path::decode("/a"_view).visit(inspect, invalid);

#endif
}

#ifdef TOOLCHAIN_WINDOWS

VALIDATION_TEST(SystemPath, long_paths) {
  const View::Bytes roots[] = {"C:/"_view, "//server/share/"_view};
  const auto invalid = [&] { EXPECT(False); };
  for (const auto root : roots) {
    Thread::Bytes input(root);
    input.append('a', 247 - input.get_size());

    const auto inspect = [&](Path& path) {
      const auto original = path;
      EXPECT(path.get_native().get_view().slice(0, 4) != "\\\\?\\"_view);
      ASSERT(path.append("b"_view));
      EXPECT_EQ(path.get_native().get_view().slice(0, 4), "\\\\?\\"_view);
      EXPECT_EQ(path.get_parent(), original);

      const auto round_trip = [&](const Path& decoded) {
        EXPECT_EQ(decoded, path);
      };

      Path::decode(path.get_native().get_view()).visit(round_trip, invalid);
    };

    Path::decode(input.get_view()).visit(inspect, invalid);
  }

  Thread::Bytes unicode("C:/"_view);
  for (Count index = 0; index < 100; ++index) {
    unicode.concat("\xF0\x9F\x90\xA1"_view);
  }

  const auto inspect_unicode = [&](const Path& path) {
    EXPECT(path.get_native().get_view().slice(0, 4) != "\\\\?\\"_view);
  };

  Path::decode(unicode.get_view()).visit(inspect_unicode, invalid);
}

#endif

VALIDATION_TEST(SystemPath, root) {
  const auto inspect = [&](const Path& path) {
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
  Path::decode("[work]:/one/two"_view).visit(inspect, invalid);

#ifdef TOOLCHAIN_WINDOWS

  Path::decode("Z:/one/two"_view).visit(inspect, invalid);
  Path::decode("//server/share/one/two"_view).visit(inspect, invalid);

#else

  Path::decode("/one/two"_view).visit(inspect, invalid);

#endif
}

VALIDATION_TEST(SystemPath, extensions) {
  const View::Bytes inputs[] = {
    "[work]:/.main"_view, "[work]:/main."_view, "[work]:/archive.tar.gz"_view};

  const View::Bytes expected[] = {{}, {}, "gz"_view};
  const auto invalid = [&] { EXPECT(False); };
  for (Count index = 0; index < 3; ++index) {
    const auto inspect = [&](const Path& path) {
      EXPECT_EQ(path.get_extension(), expected[index]);
    };

    Path::decode(inputs[index]).visit(inspect, invalid);
  }
}

#else

VALIDATION_TEST(SystemPath, unsupported) {
  EXPECT_NOT(Path::decode("[work]:/"_view));
}

#endif
