# Copyright (c) 2023-present Matt Kaes and contributors

load("@tetro_toolchain//:defs.bzl", "component", "project")

# ============                Useful commands                 ============
# Build source using the local machines configuration:
#
#  bazel build :perimortem
#
# Format sources and enforce source policy:
#
#   bazel run :format
#
# Build and run all tests using the local machines configuration:
#
#   bazel run :tests
#   bazel run :tests -c opt
#
# Build and run all benchmarks locally:
#
#   bazel run :benchmarks -c opt
#
# Format, validate and package SDKs for all supported platforms:
#
#   bazel run :sdk
#
# The SDK command snapshots the clean Git commit after packaging succeeds.
#
# Run validation as a standalone WebAssembly program:
#
#   bazel run :tests_web
#
# Format one file without reviewing its comments:
#
#   bazel run :format -- --no_comment_checks source/perimortem/core/access/matrix.hpp
#
# Install the shared Bazel and VS Code configuration:
#
#   bazel run :setup
#

component(
    name = "core",
)

component(
    name = "memory",
    deps = [":core"],
)

component(
    name = "compression",
    deps = [":core", ":memory"],
)

component(
    name = "serialization",
    deps = [":core", ":memory"],
    implementation_deps = [":compression"],
)

component(
    name = "system",
    deps = [":core", ":memory", ":serialization"],
)

project(
    name = "perimortem",
    components = [
        ":compression",
        ":core",
        ":memory",
        ":serialization",
        ":system",
    ],
)
