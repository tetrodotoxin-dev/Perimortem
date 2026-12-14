// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/algorithm/search.hpp"

#include "toolchain/toolchain.hpp"
#include "toolchain/validation/benchmark.hpp"

#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;
static constexpr Count search_batch = 1024;

static constexpr Storage::Bytes source =
    "package engine.renderer\n"
    "\n"
    "using graphics.pipeline\n"
    "using math.matrix\n"
    "\n"
    "struct RenderPass {\n"
    "  width:  Int\n"
    "  height: Int\n"
    "  depth:  Int\n"
    "}\n"
    "\n"
    "func build_pipeline(pass: RenderPass) -> Pipeline {\n"
    "  if pass.width == 0 { return error(\"zero width\") }\n"
    "  while pending_jobs > 0 {\n"
    "    entity job = queue.next()\n"
    "    job.execute()\n"
    "  }\n"
    "  struct Config { samples: S32 }\n"
    "  alias PipelineRef = Pipeline\n"
    "  return pipeline.build(pass)\n"
    "}\n"
    "\n"
    "func main() -> S32 {\n"
    "  init pass = RenderPass { width: 1920, height: 1080, depth: 4 }\n"
    "  new result = build_pipeline(pass)\n"
    "  debug result.status\n"
    "  return 0\n"
    "}"_bytes;

static Harness AlgorithmSearch = {
  .name = "Searching",
};

static auto accumulate(Count& result, Storage::Option<Count> match) -> void {
  const auto found = [&](Count index) { result += index; };

  const auto missing = [&] { ++result; };

  match.visit(found, missing);
}

VALIDATION_BENCHMARK(AlgorithmSearch, 2_byte_x1024) {
  Count result = 0;
  for (Count i = 0; i < search_batch; i++) {
    accumulate(result, Algorithm::Search::match(source.get_view(), "if"_view));
  }

  Benchmark::prevent_optimization(result);
}

VALIDATION_BENCHMARK(AlgorithmSearch, 4_byte_x1024) {
  Count result = 0;
  for (Count i = 0; i < search_batch; i++) {
    accumulate(result, Algorithm::Search::match(source.get_view(), "func"_view));
  }

  Benchmark::prevent_optimization(result);
}

VALIDATION_BENCHMARK(AlgorithmSearch, 6_byte_x1024) {
  Count result = 0;
  for (Count i = 0; i < search_batch; i++) {
    accumulate(result, Algorithm::Search::match(source.get_view(), "struct"_view));
  }

  Benchmark::prevent_optimization(result);
}

VALIDATION_BENCHMARK(AlgorithmSearch, 12_byte_x1024) {
  Count result = 0;
  for (Count i = 0; i < search_batch; i++) {
    accumulate(result, Algorithm::Search::match(source.get_view(), "alias Pipeli"_view));
  }

  Benchmark::prevent_optimization(result);
}

VALIDATION_BENCHMARK(AlgorithmSearch, 62_byte_x1024) {
  constexpr auto query = "init pass = RenderPass { width: 1920, height: 1080, depth: 4 }"_view;
  Count result = 0;
  for (Count i = 0; i < search_batch; i++) {
    accumulate(result, Algorithm::Search::match(source.get_view(), query));
  }

  Benchmark::prevent_optimization(result);
}

VALIDATION_BENCHMARK(AlgorithmSearch, total_miss_x1024) {
  Count result = 0;
  for (Count i = 0; i < search_batch; i++) {
    accumulate(result, Algorithm::Search::match(source.get_view(), "zarningz"_view));
  }

  Benchmark::prevent_optimization(result);
}

VALIDATION_BENCHMARK(AlgorithmSearch, near_miss_x1024) {
  Count result = 0;
  for (Count i = 0; i < search_batch; i++) {
    accumulate(result, Algorithm::Search::match(source.get_view(), "stract"_view));
  }

  Benchmark::prevent_optimization(result);
}

VALIDATION_BENCHMARK(AlgorithmSearch, near_miss_large_x1024) {
  constexpr auto query = "init pass = RendeaPass { width: 1920, height: 1080, depth: 5 }"_view;
  Count result = 0;
  for (Count i = 0; i < search_batch; i++) {
    accumulate(result, Algorithm::Search::match(source.get_view(), query));
  }

  Benchmark::prevent_optimization(result);
}
