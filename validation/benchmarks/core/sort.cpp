// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/algorithm/sort.hpp"

#include "toolchain/toolchain.hpp"
#include "toolchain/validation/benchmark.hpp"

#include "perimortem/core/access/vector.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/system/random.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Toolchain::Validation;

static auto bytes_greater(View::Bytes lhs, View::Bytes rhs) -> Bool {
  if (lhs.get_size() != rhs.get_size()) {
    return lhs.get_size() > rhs.get_size();
  }

  for (Count i = 0; i < lhs.get_size(); i++) {
    if (lhs[i] != rhs[i]) {
      return lhs[i] > rhs[i];
    }
  }

  return false;
}

class SortWord {
 public:
  constexpr SortWord() = default;
  constexpr SortWord(View::Bytes source) : view(source) {}

  constexpr auto operator=(View::Bytes source) -> SortWord& {
    view = source;
    return *this;
  }

  constexpr auto get_size() const -> Count { return view.get_size(); }

  constexpr auto get_view() const -> View::Bytes { return view; }

  auto operator>(const SortWord& rhs) const -> Bool {
    return bytes_greater(get_view(), rhs.get_view());
  }

 private:
  View::Bytes view = View::Bytes();
};

static Storage::Vector<Count, 1 << 6> count_64;
static Storage::Vector<Count, 1 << 9> count_512;
static Storage::Vector<Count, 1 << 12> count_4k;
static Storage::Vector<Count, 1 << 14> count_16k;

// Random input keeps the benchmark on the general sorting path instead of
// favoring an ordered or reverse ordered case.
template <typename count_array>
static auto fill_random(count_array& target) -> void {
  Count* data = target.get_access().get_data();
  for (Count i = 0; i < target.get_size(); i++) {
    data[i] = Random::generate();
  }
}

static Harness Sort64Int = {
  .name = "Sorting",
  .setup = []() { fill_random(count_64); },
};

VALIDATION_BENCHMARK(Sort64Int, int_64_items) {
  Algorithm::sort(count_64.get_access());
  Benchmark::prevent_optimization(count_64[0]);
}

static Harness Sort512Int = {
  .name = "Sorting",
  .setup = []() { fill_random(count_512); },
};

VALIDATION_BENCHMARK(Sort512Int, int_512_items) {
  Algorithm::sort(count_512.get_access());
  Benchmark::prevent_optimization(count_512[0]);
}

static Harness Sort4kInt = {
  .name = "Sorting",
  .setup = []() { fill_random(count_4k); },
};

VALIDATION_BENCHMARK(Sort4kInt, int_4k_items) {
  Algorithm::sort(count_4k.get_access());
  Benchmark::prevent_optimization(count_4k[0]);
}

static Harness Sort16kInt = {
  .name = "Sorting",
  .setup = []() { fill_random(count_16k); },
};

VALIDATION_BENCHMARK(Sort16kInt, int_16k_items) {
  Algorithm::sort(count_16k.get_access());
  Benchmark::prevent_optimization(count_16k[0]);
}

static constexpr Storage::Vector<View::Bytes, 24> keyword_seeds = {{
  "as"_view,     "if"_view,     "for"_view,     "new"_view,     "via"_view,     "else"_view,
  "func"_view,   "init"_view,   "self"_view,    "true"_view,    "alias"_view,   "error"_view,
  "debug"_view,  "false"_view,  "using"_view,   "while"_view,   "entity"_view,  "object"_view,
  "return"_view, "struct"_view, "library"_view, "on_load"_view, "package"_view, "warning"_view,
}};

static constexpr Count permute_count = 16;
static constexpr Count word_width = 12;

static Storage::Bytes<keyword_seeds.get_size() * word_width * permute_count> generated_strings;
static Storage::Vector<SortWord, keyword_seeds.get_size() * permute_count> word_pool;

// Generates a larger batch of test words off of a set of source seed
// words by appending "_xx" to each one and writing it into a buffer.
//
// Stores state so it only runs the generation once regardless of how many
// string sorting tests we have.
static auto populate_words() -> void {
  static Bool populated = False;
  if (populated) {
    return;
  }

  Count generated_index = 0;
  Count word_index = 0;
  for (Count i = 0; i < keyword_seeds.get_size(); i++) {
    View::Bytes seed_word = keyword_seeds[i];
    for (Count j = 0; j < permute_count; j++) {
      auto slot = generated_strings.get_access().get_data() + generated_index;
      Data::copy(slot, seed_word.get_data(), seed_word.get_size());

      slot[seed_word.get_size()] = '_';
      slot[seed_word.get_size() + 1] = U8('0' + (j / 10) % 10);
      slot[seed_word.get_size() + 2] = U8('0' + j % 10);

      Count generated_size = seed_word.get_size() + 3;
      word_pool[word_index++] = View::Bytes(slot[0], generated_size);
      generated_index += generated_size;
    }
  }

  populated = True;
}

// Random input keeps the benchmark on the general sorting path instead of
// favoring an ordered or reverse ordered case.
template <typename word_array>
static auto fill_words(word_array& target) -> void {

  // Randomly selects 4 Byte::View chunks to fill the array with.
  for (Count i = 0; i < target.get_size(); i += 4) {
    U64 random_indexes = Random::generate();
    target[i] = word_pool[U16(random_indexes) % word_pool.get_size()];
    target[i + 1] = word_pool[U16(random_indexes >> 16) % word_pool.get_size()];
    target[i + 2] = word_pool[U16(random_indexes >> 32) % word_pool.get_size()];
    target[i + 3] = word_pool[U16(random_indexes >> 48) % word_pool.get_size()];
  }
}

static Storage::Vector<SortWord, 1 << 8> words_256;
static Storage::Vector<SortWord, 1 << 12> words_4k;
static Storage::Vector<SortWord, 1 << 14> words_16k;

static Harness SortStrings256 = {
  .name = "Sorting",
  .init = populate_words,
  .setup = []() { fill_words(words_256); },
};

VALIDATION_BENCHMARK(SortStrings256, views_256) {
  Algorithm::sort(words_256.get_access());

  Count sorted_str_size = words_256[0].get_size();
  Benchmark::prevent_optimization(sorted_str_size);
}

static Harness SortStrings4k = {
  .name = "Sorting",
  .init = populate_words,
  .setup = []() { fill_words(words_4k); },
};

VALIDATION_BENCHMARK(SortStrings4k, views_4k) {
  Algorithm::sort(words_4k.get_access());

  Count sorted_str_size = words_4k[0].get_size();
  Benchmark::prevent_optimization(sorted_str_size);
}

static Harness SortStrings16k = {
  .name = "Sorting",
  .init = populate_words,
  .setup = []() { fill_words(words_16k); },
};

VALIDATION_BENCHMARK(SortStrings16k, views_16k) {
  Algorithm::sort(words_16k.get_access());

  Count sorted_str_size = words_16k[0].get_size();
  Benchmark::prevent_optimization(sorted_str_size);
}
