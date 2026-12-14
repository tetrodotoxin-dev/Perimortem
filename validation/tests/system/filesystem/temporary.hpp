// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "toolchain/validation/test.hpp"

#include "perimortem/core/storage/option.hpp"
#include "perimortem/system/filesystem/path.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::Tests {
// Temporary gives a filesystem test its own directory and removes it after the callback returns.
// Assertions that return from the callback still allow its cleanup to run.
class Temporary {
 public:
  template <typename callback_type>
  static auto with_directory(
      callback_type callback,
      Toolchain::Validation::Test::TestResult& result) -> void {
    const auto exercise = [&](System::Filesystem::Path<>& root) {
      callback(root);
      EXPECT(remove_tree(root));
    };

    const auto missing = [] {};

    create_directory(result).visit(exercise, missing);
  }

 private:
  static auto remove_tree(System::Filesystem::View::Path path) -> Bool;
  static auto create_directory(Toolchain::Validation::Test::TestResult& result)
      -> Core::Storage::Option<System::Filesystem::Path<>>;
};

}  // namespace Perimortem::Tests
