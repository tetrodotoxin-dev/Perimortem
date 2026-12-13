// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/process/args.h"

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/heap.hpp"
#include "perimortem/memory/thread/vector.hpp"
#include "perimortem/system/process/args.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

static_assert(U8(Process::Args::Type::Text) == PERIMORTEM_PROCESS_ARGS_TEXT);
static_assert(U8(Process::Args::Type::Flag) == PERIMORTEM_PROCESS_ARGS_FLAG);
static_assert(U8(Process::Args::Type::Unsigned) == PERIMORTEM_PROCESS_ARGS_UNSIGNED);
static_assert(U8(Process::Args::Type::Signed) == PERIMORTEM_PROCESS_ARGS_SIGNED);
static_assert(U8(Process::Args::Type::Real) == PERIMORTEM_PROCESS_ARGS_REAL);

static auto valid_view(perimortem_view_bytes bytes) -> Bool {
  return bytes.data || bytes.size == 0;
}

static auto from_abi(perimortem_view_bytes bytes) -> View::Bytes {
  return bytes.size == 0 ? View::Bytes() : View::Bytes(bytes.data[0], bytes.size);
}

static auto from_abi(perimortem_process_args_rule rule) -> Process::Args::Rule {
  return Process::Args::Rule(Process::Args::Type(rule.type), rule.required, rule.extra);
}

static auto to_abi(View::Bytes bytes) -> perimortem_view_bytes {
  return perimortem_view_bytes(bytes.get_data(), bytes.get_size());
}

auto perimortem_process_args_create(
    const perimortem_view_bytes* arguments,
    Count argument_count,
    perimortem_process_args_config config) -> perimortem_process_args* {
  const Bool summary_valid = valid_view(config.summary);
  const Bool positional_valid = valid_view(config.positional_description);
  if ((!arguments && argument_count != 0) || (!config.options && config.option_count != 0) ||
      !summary_valid || !positional_valid) {
    return nullptr;
  }

  Thread::Vector<Process::Args::Option> options;
  for (Count index = 0; index < config.option_count; ++index) {
    const auto& option = config.options[index];
    const Bool name_valid = valid_view(option.name);
    const Bool description_valid = valid_view(option.description);
    if (!name_valid || !description_valid) {
      return nullptr;
    }

    options.insert(
        Process::Args::Option(
            from_abi(option.name), from_abi(option.description), from_abi(option.rule)));
  }

  Thread::Vector<View::Bytes> input;
  for (Count index = 0; index < argument_count; ++index) {
    const auto argument = arguments[index];
    if (!valid_view(argument)) {
      return nullptr;
    }

    input.insert(from_abi(argument));
  }

  const Process::Args::Configuration configuration(
      from_abi(config.summary), options.get_view(), from_abi(config.positional),
      from_abi(config.positional_description));
  const auto parse = [&] { return Process::Args::parse(input.get_view(), configuration); };

  const auto block = Allocator::Heap::allocate<Process::Args>(1);
  auto& args = Allocator::Heap::construct(block.get_data(), parse);
  void* storage = &args;
  return Data::cast<perimortem_process_args>(storage);
}

auto perimortem_process_args_is_valid(const perimortem_process_args* args) -> U8 {
  return args ? Data::cast<Process::Args>(args)->is_valid().value : 0;
}

static auto values_for(const perimortem_process_args* args, perimortem_view_bytes name)
    -> View::Vector<View::Bytes> {
  const Bool name_valid = valid_view(name);
  if (!args || !name_valid) {
    return {};
  }

  return (*Data::cast<Process::Args>(args))[from_abi(name)];
}

auto perimortem_process_args_query_count(
    const perimortem_process_args* args,
    perimortem_view_bytes name) -> Count {
  return values_for(args, name).get_size();
}

auto perimortem_process_args_query(
    const perimortem_process_args* args,
    perimortem_view_bytes name,
    Count index) -> perimortem_option_view_bytes {
  const auto values = values_for(args, name);
  if (index >= values.get_size()) {
    return {};
  }

  const auto value = values[index];
  return perimortem_option_view_bytes(value.get_data(), value.get_size());
}

auto perimortem_process_args_get_positional_count(const perimortem_process_args* args) -> Count {
  return args ? Data::cast<Process::Args>(args)->get_positional_count() : 0;
}

auto perimortem_process_args_get_positional(const perimortem_process_args* args, Count index)
    -> perimortem_option_view_bytes {
  if (!args) {
    return {};
  }

  const auto present = [](View::Bytes value) {
    return perimortem_option_view_bytes(value.get_data(), value.get_size());
  };

  const auto missing = [] { return perimortem_option_view_bytes(); };

  return Data::cast<Process::Args>(args)->get_positional(index).visit(present, missing);
}

auto perimortem_process_args_get_help(const perimortem_process_args* args)
    -> perimortem_view_bytes {
  return to_abi(args ? Data::cast<Process::Args>(args)->get_help() : View::Bytes());
}

auto perimortem_process_args_destroy(perimortem_process_args* args) -> void {
  if (!args) {
    return;
  }

  Allocator::Heap::deallocate(Allocation<Process::Args>(Data::cast<Process::Args>(args), 1), 1);
}
