// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/storage/table.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;

constexpr Storage::Vector<Storage::Pair<View::Bytes, U8>, 23> keyword_source = {{
  Storage::Pair<View::Bytes, U8>{"as"_view, 1},
  {"if"_view, 2},
  {"for"_view, 3},
  {"new"_view, 4},
  {"else"_view, 5},
  {"func"_view, 6},
  {"init"_view, 7},
  {"self"_view, 8},
  {"true"_view, 9},
  {"alias"_view, 10},
  {"debug"_view, 11},
  {"error"_view, 12},
  {"false"_view, 13},
  {"using"_view, 14},
  {"while"_view, 15},
  {"entity"_view, 16},
  {"object"_view, 17},
  {"return"_view, 18},
  {"struct"_view, 19},
  {"library"_view, 20},
  {"on_load"_view, 21},
  {"package"_view, 22},
  {"warning"_view, 23},
}};

constexpr Storage::Table<U32, keyword_source> keyword_lookup;
static_assert(__is_same(decltype(keyword_lookup.find("as"_view)), Storage::Option<const U32&>));

constexpr Storage::Vector<Storage::Pair<View::Bytes, View::Bytes>, 8> word_source = {{
  Storage::Pair<View::Bytes, View::Bytes>{"a"_view, "b"_view},
  {"b"_view, "test"_view},
  {"longer?"_view, "shorter"_view},
  {"possible?"_view, "maybe!"_view},
  {"happy"_view, "feeling glad"_view},
  {"sunshine"_view, "in a bag"_view},
  {"useless"_view, "not for long"_view},
  {"future"_view, "comming on"_view},
}};

constexpr Storage::Table<View::Bytes, word_source> word_lookup;

struct TypeMetadata {
  View::Bytes name = View::Bytes();

  Count byte_size = 0;
  Bool exposed = False;
};

constexpr Storage::Vector<Storage::Pair<View::Bytes, TypeMetadata>, 3> metadata_source = {{
  Storage::Pair<View::Bytes, TypeMetadata>{"Vec2D"_view, {"Vec2D"_view, 8, True}},
  {"Vec3D"_view, {"Vec3D"_view, 12, True}},
  {"Sampler2D"_view, {"Sampler2D"_view, 0, False}},
}};

constexpr Storage::Table<TypeMetadata, metadata_source> metadata_lookup;

constexpr auto make_limit_key(Count index) -> U8 {
  return U8(index);
}

constexpr Storage::Vector<U8, U8(-1)> limit_keys(make_limit_key);

constexpr auto make_limit_entry(Count index) -> Storage::Pair<View::Bytes, U8> {
  return {View::Bytes(limit_keys[index], 1), U8(index)};
}

constexpr Storage::Vector<Storage::Pair<View::Bytes, U8>, U8(-1)> limit_source(make_limit_entry);

constexpr Storage::Table<U8, limit_source> limit_lookup;

static Harness StaticTable = {
  .name = "Core::Storage::Table",
};

VALIDATION_TEST(StaticTable, keyword_table) {
  for (Count i = 0; i < keyword_source.get_size(); i++) {
    auto value = keyword_lookup.find(keyword_source[i].key);
    ASSERT(value);

    auto reference_visitor = [&](U32 selected) { EXPECT_EQ(selected, keyword_source[i].value); };

    auto none_visitor = []() {};

    value.visit(reference_visitor, none_visitor);
  }

  EXPECT_NOT(keyword_lookup.find("unknown"_view));
  EXPECT_NOT(keyword_lookup.find("a"_view));
  EXPECT_NOT(keyword_lookup.find("As"_view));
  EXPECT_NOT(keyword_lookup.find(""_view));
  EXPECT_NOT(keyword_lookup.find("rutern"_view));
  EXPECT_NOT(keyword_lookup.find("errrr"_view));
}

VALIDATION_TEST(StaticTable, word_table) {
  for (Count i = 0; i < word_source.get_size(); i++) {
    auto value = word_lookup.find(word_source[i].key);
    ASSERT(value);

    auto reference_visitor = [&](View::Bytes selected) {
      EXPECT_TEXT(selected, word_source[i].value);
    };

    auto none_visitor = []() {};

    value.visit(reference_visitor, none_visitor);
  }

  EXPECT_NOT(word_lookup.find("unknown"_view));
  EXPECT_NOT(word_lookup.find("c"_view));
  EXPECT_NOT(word_lookup.find("As"_view));
  EXPECT_NOT(word_lookup.find(""_view));
  EXPECT_NOT(word_lookup.find("rutern"_view));
  EXPECT_NOT(word_lookup.find("errrr"_view));
}

VALIDATION_TEST(StaticTable, find) {
  const auto vec = metadata_lookup.find("Vec3D"_view);
  ASSERT(vec);

  auto reference_visitor = [&](const TypeMetadata& metadata) {
    EXPECT_TEXT(metadata.name, "Vec3D"_view);
    EXPECT_EQ(metadata.byte_size, 12);
    EXPECT(metadata.exposed);
  };

  auto none_visitor = [] {};

  vec.visit(reference_visitor, none_visitor);

  EXPECT_NOT(metadata_lookup.find("Missing"_view));
  EXPECT_NOT(metadata_lookup.find(""_view));
}

VALIDATION_TEST(StaticTable, entry_limit) {
  for (Count i = 0; i < limit_source.get_size(); i++) {
    auto value = limit_lookup.find(limit_source[i].key);
    ASSERT(value);

    auto reference_visitor = [&](U8 selected) { EXPECT_EQ(selected, U8(i)); };

    auto none_visitor = []() {};

    value.visit(reference_visitor, none_visitor);
  }
}
