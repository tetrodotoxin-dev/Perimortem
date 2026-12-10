// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include <stdio.h>

#include "toolchain/validation/test.hpp"

#include "perimortem/system/filesystem/directory.hpp"
#include "perimortem/system/filesystem/path.hpp"
#include "perimortem/system/random.hpp"

namespace Perimortem::Tests {

auto remove_directory(System::Filesystem::View::Path path) -> Bool;
auto remove_tree(System::Filesystem::View::Path path) -> Bool;

// Creates a unique temporary tree and removes it after the callback returns.
// Assertions that return from the callback still allow its cleanup to run.
template <typename callback_type>
auto with_directory(callback_type callback, Toolchain::Validation::Test::TestResult& result)
    -> void {
  const auto missing = [&] { EXPECT(False); };

  const auto create = [&](System::Filesystem::Path<>& root) {
    char name[80];
    const S32 size =
        snprintf(name, sizeof(name), "perimortem-\xe7\x95\x8c-%016llx", System::Random::generate());
    ASSERT(size > 0);
    ASSERT(Count(size) < sizeof(name));
    ASSERT(root.append(Core::View::Bytes(name[0], Count(size))));

    ASSERT(System::Filesystem::Directory::create(root));
    callback(root);
    EXPECT(remove_tree(root));
  };

  System::Filesystem::Path<>::decode("[temp]:/"_view).visit(create, missing);
}

}  // namespace Perimortem::Tests
