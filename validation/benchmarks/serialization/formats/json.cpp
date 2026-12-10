// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "toolchain/toolchain.hpp"
#include "toolchain/validation/benchmark.hpp"

#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/textual.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/serialization/formats/json/blueprint.hpp"
#include "perimortem/serialization/formats/json/node.hpp"
#include "perimortem/system/filesystem/file.hpp"
#include "perimortem/system/filesystem/path.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Perimortem::Serialization;
using namespace Toolchain::Validation;

static constexpr Count json_batch = 1024;

#if defined(TOOLCHAIN_LINUX) || defined(TOOLCHAIN_WINDOWS)

static Storage::Bytes<1 << 15> json_data;
static Writer::Textual json_text(json_data);

static auto reject_json() -> void {
  Diagnostics::Log::fatal("JSON benchmark input does not match Perimortem's parser profile."_view);
}

static auto load_json(View::Bytes source_path) -> void {
  Thread::Bytes location("[work]:/"_view);
  location.concat(source_path);

  auto path = Filesystem::Path<>::decode(location.get_view());
  const auto load_source = [](const Filesystem::Path<>& selected) {
    auto source = Filesystem::File::read(selected);
    auto value_visitor = [](const Global::Bytes& contents) {
      json_text.set_pointer(0);
      json_text << contents;
    };

    auto none_visitor = [] {
      Diagnostics::Log::fatal("Unable to load JSON benchmark source."_view);
    };

    source.visit(value_visitor, none_visitor);
  };

  const auto invalid_path = [] {
    Diagnostics::Log::fatal("JSON benchmark source path is invalid."_view);
  };

  path.visit(load_source, invalid_path);
}

#endif

static Harness JsonBlueprint = {
  .name = "Json",
};

VALIDATION_BENCHMARK(JsonBlueprint, blueprint_x1024) {
  Count size = 0;
  Allocator::Arena arena;
  for (Count i = 0; i < json_batch; i++) {
    const Formats::Json::Blueprint result_members[] = {
      {"name"_view, "ttx"_view},
      {"version"_view, "1.0"_view},
    };

    const Formats::Json::Blueprint members[] = {
      {"jsonrpc"_view, "2.0"_view},
      {"id"_view, 1},
      {"result"_view, Formats::Json::Blueprint::object(result_members)},
    };

    Formats::Json::Node node = Formats::Json::Blueprint::object(members).construct(arena);

    size += node.get_size();
    arena.reset();
  }

  Benchmark::prevent_optimization(size);
}

#if defined(TOOLCHAIN_LINUX) || defined(TOOLCHAIN_WINDOWS)

static Harness JsonSmall = {
  .name = "Json",
  .init = []() { load_json("validation/data/json/test.json"_view); },
};

VALIDATION_BENCHMARK(JsonSmall, small_x1024) {
  Count size = 0;
  const auto consume = [&size](const Formats::Json::Node& node) { size += node.get_size(); };

  Allocator::Arena arena;
  for (Count i = 0; i < json_batch; i++) {
    Formats::Json::Node::parse(arena, json_text).visit(consume, reject_json);
    arena.reset();
  }

  Benchmark::prevent_optimization(size);
}

static Harness JsonTokenizeRpc = {
  .name = "Json",
  .init = []() { load_json("validation/data/json/tokenize_rpc.json"_view); },
};

VALIDATION_BENCHMARK(JsonTokenizeRpc, tokenize_rpc_x1024) {
  Count size = 0;
  const auto consume = [&size](const Formats::Json::Node& node) { size += node.get_size(); };

  Allocator::Arena arena;
  for (Count i = 0; i < json_batch; i++) {
    Formats::Json::Node::parse(arena, json_text).visit(consume, reject_json);
    arena.reset();
  }

  Benchmark::prevent_optimization(size);
}

static Harness JsonInitRpc = {
  .name = "Json",
  .init = []() { load_json("validation/data/json/init_rpc.json"_view); },
};

VALIDATION_BENCHMARK(JsonInitRpc, jsonrpc_init_x1024) {
  Count size = 0;
  const auto consume = [&size](const Formats::Json::Node& node) { size += node.get_size(); };

  Allocator::Arena arena;
  for (Count i = 0; i < json_batch; i++) {
    Formats::Json::Node::parse(arena, json_text).visit(consume, reject_json);
    arena.reset();
  }

  Benchmark::prevent_optimization(size);
}

#endif
