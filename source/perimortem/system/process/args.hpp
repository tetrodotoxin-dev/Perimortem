// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/vector.hpp"
#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/memory/global/vector.hpp"

namespace Perimortem::System::Process {
// Args validates a command line against named options and a positional rule.
//
// Each Args owns its query values and rendered help in process heap storage. Another thread may
// query or destroy it after a synchronized handoff. Its Views remain valid until destruction.
class Args {
 public:
  enum class Type : U8 { Text, Flag, Unsigned, Signed, Real };

  // Required is the minimum occurrence count. Extra allows that many more occurrences, or unlimited
  // occurrences with -1. The default rule accepts zero occurrences.
  class Rule {
   public:
    Type type = Type::Text;
    Count required = 0;
    S64 extra = 0;
  };

  class Option {
   public:
    Core::View::Bytes name;
    Core::View::Bytes description;
    Rule rule;
  };

  class Configuration {
   public:
    Core::View::Bytes summary;
    Core::View::Vector<Option> options;
    Rule positional;
    Core::View::Bytes positional_description;
  };

  // The first argument supplies the program name. Options use `-name` or `--name`. Omitting
  // `=value` supplies true. Help uses the standard descriptor. Names are unique and omit leading
  // dashes. An unmatched negative number can be positional under a signed or real rule. Positional
  // values must be nonempty. Quotes and backslashes supplied by the runtime are value bytes.
  //
  // Parse copies the query data and renders help. The input Views can expire after it returns.
  static EXPORTED(PERIMORTEM) auto parse(
      Core::View::Vector<Core::View::Bytes> arguments,
      Configuration configuration) -> Args;

  Args(const Args&) = delete;
  auto operator=(const Args&) -> Args& = delete;

  // Checks option syntax, occurrence limits and value types. Numbers and flags follow
  // Reader::Textual syntax and must consume the entire value. Text preserves the original bytes.
  // Applications decide whether values make sense for their own operations.
  constexpr auto is_valid() const -> Bool { return valid; }

  // The values of a named option retain their order from the command line. A missing option returns
  // an empty vector.
  EXPORTED(PERIMORTEM) auto operator[](Core::View::Bytes name) const
      -> Core::View::Vector<Core::View::Bytes>;

  EXPORTED(PERIMORTEM) auto get_positional_count() const -> Count;

  // Returns the positional value at index when present.
  EXPORTED(PERIMORTEM) auto get_positional(Count index) const
      -> Core::Storage::Option<Core::View::Bytes>;

  // Returns the rendered help, including for invalid command lines.
  EXPORTED(PERIMORTEM) auto get_help() const -> Core::View::Bytes;

 private:
  class Group {
   public:
    Core::View::Bytes name;
    Memory::Global::Vector<Core::View::Bytes> values;
  };

  Args(Core::View::Vector<Core::View::Bytes> arguments, Configuration configuration);

  Memory::Global::Bytes text;
  Memory::Global::Vector<Core::View::Bytes> positional;
  Memory::Global::Vector<Group> groups;
  Memory::Global::Bytes help;
  Bool valid = True;
};

}  // namespace Perimortem::System::Process
