// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "perimortem/core/view/null_terminated.hpp"

namespace Perimortem::Serialization::Formats::Json {
// Text writes quoted JSON strings for both native and compiled trees. It escapes control bytes
// without interpreting the contents as Unicode so either formatter can reproduce arbitrary bytes.
class Text {
 public:
  // Common control bytes use their short JSON escapes. Remaining C0 bytes use `\u00XX`, while every
  // other byte except quote and backslash is copied without interpretation. This preserves
  // arbitrary byte strings through formatting.
  template <typename writer_type>
  static auto write_string(writer_type& stream, Core::View::Bytes string) -> void {
    stream << "\""_view;

    constexpr auto hex_digits = "0123456789ABCDEF"_view;
    Count start = 0;
    for (Count i = 0; i < string.get_size(); i++) {
      Core::View::Bytes escaped;
      switch (string[i]) {
      case '"':
        escaped = "\\\""_view;
        break;

      case '\\':
        escaped = "\\\\"_view;
        break;

      case '\b':
        escaped = "\\b"_view;
        break;

      case '\f':
        escaped = "\\f"_view;
        break;

      case '\n':
        escaped = "\\n"_view;
        break;

      case '\r':
        escaped = "\\r"_view;
        break;

      case '\t':
        escaped = "\\t"_view;
        break;

      default:
        if (string[i] < 0x20) {
          stream << string.slice(start, i - start);
          stream << "\\u00"_view;
          stream << hex_digits.slice(string[i] >> 4, 1);
          stream << hex_digits.slice(string[i] & 0x0F, 1);
          start = i + 1;
        }

        continue;
      }

      stream << string.slice(start, i - start);
      stream << escaped;
      start = i + 1;
    }

    stream << string.slice(start);
    stream << "\""_view;
  }
};

}  // namespace Perimortem::Serialization::Formats::Json
