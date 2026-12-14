// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/algorithm/search.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;

static Harness AlgoSearch = {
  .name = "Core::Algorithm::Search",
};

static auto expect_index(Storage::Option<Count> actual, Count expected, Test::TestResult& result)
    -> void {
  const auto found = [&](Count index) { EXPECT_EQ(index, expected); };

  const auto missing = [&] { EXPECT(False); };

  actual.visit(found, missing);
}

template <Count size>
auto place_text(Storage::Bytes<size>& source, View::Bytes text, Count location) -> void {
  Data::copy(source.get_access().get_data() + location, text.get_data(), text.get_size());
}

template <Count size>
auto make_search_source(View::Bytes text, Count location) -> Storage::Bytes<size> {
  Storage::Bytes<size> source;
  for (Count index = 0; index < source.get_size(); index++) {
    source[index] = U8('x');
  }

  place_text(source, text, location);
  return source;
}

VALIDATION_TEST(AlgoSearch, boundaries) {
  expect_index(Algorithm::Search::match(""_view, ""_view), Count(0), result);
  expect_index(Algorithm::Search::match("abc"_view, ""_view), Count(0), result);
  EXPECT_NOT(Algorithm::Search::match(""_view, "abc"_view));
  expect_index(Algorithm::Search::match("a"_view, "a"_view), Count(0), result);
  EXPECT_NOT(Algorithm::Search::match("a"_view, "b"_view));
}

VALIDATION_TEST(AlgoSearch, byte_offset) {
  Storage::Bytes<160> source;
  for (Count i = 0; i < source.get_size(); i++) {
    source[i] = 'a';
  }

  source[97] = '\\';

  expect_index(Algorithm::Search::match(source, U8('\\')), Count(97), result);
  EXPECT_NOT(Algorithm::Search::match(source, U8('z')));
}

VALIDATION_TEST(AlgoSearch, extrema) {
  const U32 values[] = {4, 2, 7, 2, 7};

  const View::Vector<U32> source(values);
  const auto single = source.slice(0, 1);
  const View::Vector<U32> empty;

  expect_index(Algorithm::Search::min(source), 1, result);
  expect_index(Algorithm::Search::max(source), 2, result);
  expect_index(Algorithm::Search::min(single), 0, result);
  expect_index(Algorithm::Search::max(single), 0, result);
  EXPECT_NOT(Algorithm::Search::min(empty));
  EXPECT_NOT(Algorithm::Search::max(empty));
}

VALIDATION_TEST(AlgoSearch, values) {
  const U32 values[] = {4, 2, 7, 2};

  const View::Vector<U32> source(values);
  expect_index(Algorithm::Search::match(source, U32(7)), Count(2), result);
  EXPECT_NOT(Algorithm::Search::match(source, U32(9)));
}

VALIDATION_TEST(AlgoSearch, predicate) {
  const U32 values[] = {4, 2, 7, 8};

  const View::Vector<U32> source(values);
  const auto odd = [](U32 value) { return value % 2 != 0; };

  const auto above_range = [](U32 value) { return value > 16; };

  expect_index(Algorithm::Search::candidate(source, odd), Count(2), result);
  EXPECT_NOT(Algorithm::Search::candidate(source, above_range));
}

VALIDATION_TEST(AlgoSearch, match) {
  constexpr auto test_word = "world"_view;
  expect_index(
      Algorithm::Search::match(make_search_source<5>(test_word, 0), test_word), Count(0), result);
  expect_index(
      Algorithm::Search::match(make_search_source<70>(test_word, 0), test_word), Count(0), result);
  expect_index(
      Algorithm::Search::match(make_search_source<70>(test_word, 40), test_word), Count(40),
      result);
  expect_index(
      Algorithm::Search::match(make_search_source<70>(test_word, 65), test_word), Count(65),
      result);
}

VALIDATION_TEST(AlgoSearch, vectorized_match) {
  constexpr auto test_word = "world"_view;
  constexpr auto near_match = "woold"_view;
  constexpr Count avx2_width = 32;
  constexpr Count match_location = avx2_width * 30 - 2;
  constexpr Count near_match_locations[] = {
    avx2_width - 2, avx2_width * 5, avx2_width * 11 - 2, avx2_width * 17, avx2_width * 23 - 2,
  };

  auto source = make_search_source<1240>(test_word, match_location);
  for (Count location : near_match_locations) {
    place_text(source, near_match, location);
  }

  // False candidates share the first and last bytes used by the AVX2 filter. The valid match
  // crosses a 32 byte boundary, forcing its verification load to span two vector regions.
  expect_index(Algorithm::Search::match(source, test_word), match_location, result);

  place_text(source, near_match, match_location);
  EXPECT_NOT(Algorithm::Search::match(source, test_word));
}

VALIDATION_TEST(AlgoSearch, vector_tail) {
  constexpr auto word = "first"_view;
  auto source = make_search_source<101>(word, 96);
  place_text(source, "frost"_view, 31);
  place_text(source, word, 58);

  expect_index(Algorithm::Search::match(source.get_view().slice(0, 63), word), Count(58), result);
  expect_index(Algorithm::Search::match(source, word), Count(58), result);
  expect_index(Algorithm::Search::match(source.get_view().slice(63), word), Count(33), result);

  place_text(source, word, 31);
  expect_index(Algorithm::Search::match(source.get_view().slice(0, 63), word), Count(31), result);

  auto bytes = make_search_source<64>("a"_view, 63);
  expect_index(
      Algorithm::Search::match(bytes.get_view().slice(32, 32), U8('a')), Count(31), result);
  EXPECT_NOT(Algorithm::Search::match(bytes.get_view().slice(32, 31), U8('a')));
}

VALIDATION_TEST(AlgoSearch, multiple_matches) {
  constexpr auto test_word = "perimortem testing"_view;
  constexpr Storage::Vector<Count, 12> word_locations = {{
    12,
    120,
    245,
    381,
    422,
    589,
    690,
    690 + test_word.get_size(),
    690 + test_word.get_size() * 2,
    690 + test_word.get_size() * 3,
    810,
    830,
  }};

  Storage::Bytes<word_locations[word_locations.get_size() - 1] + test_word.get_size() + 1>
      test_text;
  for (Count i = 0; i < word_locations.get_size(); i++) {
    place_text(test_text, test_word, word_locations[i]);
  }

  for (Count i = 0; i < word_locations.get_size(); i++) {
    expect_index(Algorithm::Search::match(test_text, test_word), word_locations[i], result);
    place_text(test_text, "deleted"_view, word_locations[i]);
  }
}

VALIDATION_TEST(AlgoSearch, very_large_key) {
  constexpr auto test_word = "perimortem testing on very large strings"_view;
  constexpr Storage::Vector<Count, 11> word_locations = {{
    12,
    120,
    245,
    381,
    422,
    589,
    690,
    690 + test_word.get_size(),
    690 + test_word.get_size() * 2,
    690 + test_word.get_size() * 3,
    930,
  }};

  Storage::Bytes<word_locations[word_locations.get_size() - 1] + test_word.get_size() + 1>
      test_text;
  for (Count i = 0; i < word_locations.get_size(); i++) {
    place_text(test_text, test_word, word_locations[i]);
  }

  for (Count i = 0; i < word_locations.get_size(); i++) {
    expect_index(Algorithm::Search::match(test_text, test_word), word_locations[i], result);
    place_text(test_text, "deleted"_view, word_locations[i]);
  }
}
