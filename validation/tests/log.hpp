// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "perimortem/core/view/bytes.hpp"

namespace Perimortem::Tests {
// Tests install this sink only while they inspect Perimortem diagnostics. The common runner neither
// redirects application logging nor depends on it.
class Log {
 public:
  static auto begin() -> void;
  static auto end() -> void;
  static auto captured_message() -> Core::View::Bytes;
  static auto captured_count() -> Count;
  static auto warning_contains(Core::View::Bytes message) -> bool;
  static auto error_contains(Core::View::Bytes message) -> bool;
};

}  // namespace Perimortem::Tests
