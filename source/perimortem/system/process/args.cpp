// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/args.hpp"

#ifdef TOOLCHAIN_LINUX

#include <unistd.h>

#endif

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/algorithm/search.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/reader/textual.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/pair.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/thread/vector.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

static auto basename(View::Bytes path) -> View::Bytes {
  for (Count i = path.get_size(); i > 0; i--) {
    if (path[i - 1] == '/' || path[i - 1] == '\\') {
      return path.slice(i);
    }
  }

  return path;
}

#ifdef TOOLCHAIN_LINUX

static auto process_name(Access::Bytes path) -> View::Bytes {
  const S64 size =
      readlink("/proc/self/exe", Data::cast<char>(path.get_data()), CppSize(path.get_size()));
  if (size > 0 && Count(size) < path.get_size()) {
    return basename(path.get_view().slice(0, Count(size)));
  }

  return "process"_view;
}

#endif

static auto parse_option(View::Bytes argument) -> Storage::Pair<View::Bytes, View::Bytes> {
  const Count prefix = argument[1] == '-' ? 2 : 1;
  const auto option = argument.slice(prefix);
  const auto split = [&](Count equals) -> Storage::Pair<View::Bytes, View::Bytes> {
    return {option.slice(0, equals), option.slice(equals + 1)};
  };

  const auto flag = [&]() -> Storage::Pair<View::Bytes, View::Bytes> {
    return {option, "true"_view};
  };

  return Algorithm::Search::match(option, U8('=')).visit(split, flag);
}

static auto valid_name(View::Bytes name) -> Bool {
  if (name.is_empty() || name[0] == '-') {
    return False;
  }

  for (Count index = 0; index < name.get_size(); ++index) {
    const U8 byte = name[index];
    if (byte <= ' ' || byte == '=') {
      return False;
    }
  }

  return True;
}

static auto valid_rule(Process::Args::Rule rule) -> Bool {
  return rule.extra >= -1 && U8(rule.type) <= U8(Process::Args::Type::Real);
}

static auto permits_count(Process::Args::Rule rule, Count count) -> Bool {
  if (count < rule.required) {
    return False;
  }

  return rule.extra == -1 || count - rule.required <= Count(rule.extra);
}

static auto valid_value(Process::Args::Type type, View::Bytes value) -> Bool {
  Reader::Textual reader(value);
  switch (type) {
  case Process::Args::Type::Text:
    return True;
  case Process::Args::Type::Flag:
    reader.read_flag();
    break;
  case Process::Args::Type::Unsigned:
    reader.read_unsigned();
    break;
  case Process::Args::Type::Signed:
    reader.read_signed();
    break;
  case Process::Args::Type::Real:
    reader.read_r64();
    break;
  default:
    return False;
  }

  const auto complete = [&](Count position) { return Bool(position == value.get_size()); };

  const auto missing = [] { return False; };

  return reader.get_location().visit(complete, missing);
}

static auto log_argument_error(View::Bytes message, View::Bytes argument) -> void {
  const auto describe = [&](Diagnostics::Message& output) { output << message << ' ' << argument; };

  Diagnostics::Message::write<256>(Diagnostics::Log::Level::Error, describe);
}

static constexpr auto help_label_size(View::Bytes key) -> Count {
  return key.is_empty() ? "<value>"_view.get_size() : Count(key.get_size() + 1);
}

static auto append_help_label(Global::Bytes& output, View::Bytes key) -> void {
  output.concat("  "_view);
  if (key.is_empty()) {
    output.concat("<value>"_view);
    return;
  }

  output.append(U8('-'));
  output.concat(key);
}

static auto append_help_option(
    Global::Bytes& output,
    const Process::Args::Option& option,
    Count width) -> void {
  append_help_label(output, option.name);
  output.append(U8(' '), width - help_label_size(option.name));
  output.concat(option.description);
  output.append('\n');
}

static auto render_help(
    Global::Bytes& output,
    View::Bytes invocation,
    Process::Args::Configuration config) -> void {
  const auto rule = config.positional;
  const Bool show_positional = rule.required != 0 || rule.extra != 0;
  Count width = show_positional ? help_label_size({}) : Count();
  for (Count index = 0; index < config.options.get_size(); ++index) {
    width = Math::Scalar::max(width, help_label_size(config.options[index].name));
  }

  width += 2;

  output.concat("usage: "_view);
  if (!invocation.is_empty()) {
    output.concat(basename(invocation));
  } else {

#ifdef TOOLCHAIN_LINUX

    Storage::Bytes<512> path;
    output.concat(process_name(path.get_access()));

#else

    output.concat("process"_view);

#endif
  }

  output.concat(" [arguments]\n\n"_view);
  if (!config.summary.is_empty()) {
    output.concat(config.summary);
    output.concat("\n\n"_view);
  }

  output.concat("arguments:\n"_view);
  if (show_positional) {
    const Process::Args::Option positional({}, config.positional_description, rule);
    append_help_option(output, positional, width);
  }

  for (Count index = 0; index < config.options.get_size(); ++index) {
    append_help_option(output, config.options[index], width);
  }
}

static auto store_text(Global::Bytes& storage, View::Bytes source) -> View::Bytes {
  const Count offset = storage.get_size();
  storage.concat(source);
  return storage.get_view().slice(offset, source.get_size());
}

static auto find_option(View::Vector<Process::Args::Option> options, View::Bytes name)
    -> Storage::Option<Count> {
  const auto matches = [name](const Process::Args::Option& option) { return option.name == name; };

  return Algorithm::Search::candidate(options, matches);
}

auto Process::Args::parse(View::Vector<View::Bytes> arguments, Configuration configuration)
    -> Args {
  return Args(arguments, configuration);
}

Process::Args::Args(View::Vector<View::Bytes> arguments, Configuration configuration) {
  Thread::Vector<Option> options;
  auto& positional_rule = configuration.positional;
  if (!valid_rule(positional_rule)) {
    log_argument_error("invalid positional configuration"_view, "<value>"_view);
    valid = False;
    positional_rule = Rule();
  }

  for (Count index = 0; index < configuration.options.get_size(); ++index) {
    const auto option = configuration.options[index];
    if (option.name == "help"_view) {
      continue;
    }

    const Bool named = valid_name(option.name);
    const Bool supported = valid_rule(option.rule);
    const Bool unique = !find_option(options, option.name);
    if (!named || !supported || !unique) {
      log_argument_error("invalid option configuration"_view, option.name);
      valid = False;
      continue;
    }

    options.insert(option);
  }

  options.insert(Option("help"_view, "Show this help."_view, Rule(Type::Flag, 0, -1)));
  groups.ensure_capacity(options.get_size());
  for (Count index = 0; index < options.get_size(); ++index) {
    groups.insert(Group(options.get_view()[index].name, Global::Vector<View::Bytes>()));
  }

  const auto configured = options.get_view();
  auto* named_groups = groups.get_access().get_data();
  const Bool signed_positional =
      positional_rule.type == Type::Signed || positional_rule.type == Type::Real;
  const Bool accepts_positional = positional_rule.required != 0 || positional_rule.extra != 0;
  for (Count index = 1; index < arguments.get_size(); ++index) {
    const auto argument = arguments[index];
    View::Bytes value = argument;
    auto* values = &positional;
    Type type = positional_rule.type;
    if (argument[0] == '-') {
      const auto option = parse_option(argument);
      const auto select = [&](Count selected) {
        value = option.value;
        values = &named_groups[selected].values;
        type = configured[selected].rule.type;
      };

      const auto missing = [&] {
        if (!signed_positional || argument[1] < '0' || argument[1] > '9') {
          values = nullptr;
        }
      };

      find_option(configured, option.key).visit(select, missing);
    }

    const Bool positional_value = values == &positional;
    if (!values || (positional_value && !accepts_positional)) {
      log_argument_error("unrecognized arg"_view, argument);
      valid = False;
      continue;
    }

    const Bool supported = valid_value(type, value);
    if (!supported || (positional_value && value.is_empty())) {
      log_argument_error("invalid arg value"_view, argument);
      valid = False;
      continue;
    }

    values->insert(value);
  }

  if (!permits_count(positional_rule, positional.get_size())) {
    log_argument_error("invalid occurrence count for"_view, "<value>"_view);
    valid = False;
  }

  for (Count index = 0; index < configured.get_size(); ++index) {
    if (!permits_count(configured[index].rule, named_groups[index].values.get_size())) {
      log_argument_error("invalid occurrence count for"_view, named_groups[index].name);
      valid = False;
    }
  }

  Count byte_count = 0;
  const auto measure = [&](View::Bytes value) {
    if (value.get_size() > Count::max - byte_count) [[unlikely]] {
      Diagnostics::Log::fatal("Args text exceeds the platform address range."_view);
    }

    byte_count += value.get_size();
  };

  const auto measure_values = [&](View::Vector<View::Bytes> values) {
    for (Count index = 0; index < values.get_size(); ++index) {
      measure(values[index]);
    }
  };

  measure_values(positional);
  for (Count index = 0; index < groups.get_size(); ++index) {
    measure(named_groups[index].name);
    measure_values(named_groups[index].values);
  }

  // Reserve the complete text block before writing any Views into it.
  text.ensure_capacity(byte_count);

  const auto store_values = [&](Global::Vector<View::Bytes>& values) {
    auto* entries = values.get_access().get_data();
    for (Count index = 0; index < values.get_size(); ++index) {
      entries[index] = store_text(text, entries[index]);
    }
  };

  store_values(positional);
  for (Count index = 0; index < groups.get_size(); ++index) {
    auto& group = named_groups[index];
    group.name = store_text(text, group.name);
    store_values(group.values);
  }

  configuration.options = configured;
  render_help(help, arguments[0], configuration);
}

auto Process::Args::operator[](View::Bytes name) const -> View::Vector<View::Bytes> {
  const auto* named_groups = groups.get_view().get_data();
  for (Count index = 0; index < groups.get_size(); ++index) {
    if (named_groups[index].name == name) {
      return named_groups[index].values.get_view();
    }
  }

  return {};
}

auto Process::Args::get_positional_count() const -> Count {
  return positional.get_size();
}

auto Process::Args::get_positional(Count index) const -> Storage::Option<View::Bytes> {
  if (index >= get_positional_count()) {
    return {};
  }

  return positional.get_view()[index];
}

auto Process::Args::get_help() const -> View::Bytes {
  return help.get_view();
}
