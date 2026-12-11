// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "toolchain/validation/test.hpp"

#include "perimortem/core/storage/option.hpp"
#include "perimortem/system/filesystem/path.hpp"
#include "perimortem/system/filesystem/view/path.hpp"

namespace Perimortem::Tests {

auto remove_directory(System::Filesystem::View::Path path) -> Bool;
auto remove_tree(System::Filesystem::View::Path path) -> Bool;
auto create_directory(Toolchain::Validation::Test::TestResult& result)
    -> Core::Storage::Option<System::Filesystem::Path<>>;

// Creates a unique temporary tree and removes it after the callback returns. Assertions that return
// from the callback still allow its cleanup to run.
template <typename callback_type>
auto with_directory(callback_type callback, Toolchain::Validation::Test::TestResult& result)
    -> void {
  const auto exercise = [&](System::Filesystem::Path<>& root) {
    callback(root);
    EXPECT(remove_tree(root));
  };

  const auto missing = [] {};

  create_directory(result).visit(exercise, missing);
}

}  // namespace Perimortem::Tests
