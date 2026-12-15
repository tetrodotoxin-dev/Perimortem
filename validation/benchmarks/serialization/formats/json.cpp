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
#include "perimortem/serialization/formats/json/compiled.hpp"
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
    Thread::Bytes bytes;
    if (!Filesystem::File::read(selected, bytes)) {
      Diagnostics::Log::fatal("Unable to load JSON benchmark source."_view);
    }

    json_text.set_pointer(0);
    json_text << bytes.get_view();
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

static Thread::Bytes compiled_rpc;
static Storage::Option<Formats::Json::Compiled> opened_rpc;
static Allocator::Arena rpc_arena;
static Formats::Json::Node arena_rpc;

static Harness JsonTokenizeRpc = {
  .name = "Json",
  .init =
      []() {
        load_json("validation/data/json/tokenize_rpc.json"_view);
        if (!Formats::Json::Compiled::compile(json_text, compiled_rpc)) {
          reject_json();
        }

        const auto store = [](Formats::Json::Compiled root) { opened_rpc = root; };

        Formats::Json::Compiled::open(compiled_rpc.get_view()).visit(store, reject_json);

        const auto keep = [](const Formats::Json::Node& root) { arena_rpc = root; };

        Formats::Json::Node::parse(rpc_arena, json_text).visit(keep, reject_json);
      },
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

static auto compile_rpc(Thread::Bytes& output) -> void {
  if (!Formats::Json::Compiled::compile(json_text, output)) {
    reject_json();
  }
}

VALIDATION_BENCHMARK(JsonTokenizeRpc, compile_rpc_x1024) {
  Thread::Bytes output;
  for (Count i = 0; i < json_batch; i++) {
    compile_rpc(output);

    Count size = output.get_size();
    Benchmark::prevent_optimization(size);
  }
}

VALIDATION_BENCHMARK(JsonTokenizeRpc, open_rpc_x1024) {
  Count size = 0;
  const auto consume = [&](Formats::Json::Compiled root) { size += root.get_size(); };

  for (Count i = 0; i < json_batch; i++) {
    Formats::Json::Compiled::open(compiled_rpc.get_view()).visit(consume, reject_json);
  }

  Benchmark::prevent_optimization(size);
}

VALIDATION_BENCHMARK(JsonTokenizeRpc, arena_lookup_x1024) {
  Count size = 0;
  for (Count i = 0; i < json_batch; i++) {
    size += arena_rpc["jsonrpc"_view].get_string().get_size();
  }

  Benchmark::prevent_optimization(size);
}

VALIDATION_BENCHMARK(JsonTokenizeRpc, compiled_lookup_x1024) {
  const auto lookup = [](Formats::Json::Compiled root) {
    Count size = 0;
    const auto read = [&](Formats::Json::Compiled value) { size += value.get_string().get_size(); };

    for (Count i = 0; i < json_batch; i++) {
      root.get_member("jsonrpc"_view).visit(read, reject_json);
    }

    Benchmark::prevent_optimization(size);
  };

  opened_rpc.visit(lookup, reject_json);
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
