# Perimortem

Perimortem is the common C++26 runtime infrastructure for the Tetrodotoxin
family of projects. It supplies shared primitives that belong below individual
products, and Tetrodotoxin's requirements define its primary direction.

As the family grows, a runtime primitive required by multiple projects can move
into Perimortem with one implementation and one contract. Domain runtimes build
on that foundation at their own boundaries. [Photophore](https://github.com/tetrodotoxin-dev/Photophore)
extends Perimortem with windowing and graphical rendering for Tetrodotoxin
applications.

Perimortem is separated into modules with explicit dependencies and SDK
packages. Tetrodotoxin projects can select the modules they require, while
independent projects can use the same slices outside the Tetrodotoxin family.

The C++ runtime is built on lightweight C headers and project owned types. This
keeps the transitive include graph controlled and preserves fast build times as
the runtime grows.

## Building and testing

Perimortem uses Tetrodotoxin's Bazel Toolchain extension. After the Git repository
is pulled you can finish setup by running the following Bazel command:

```sh
bazel run :setup
```

The toolchain creates a VSCode setup and Bazel settings local to the repository that
allows for easy cross platform C/C++ development. The VSCode project contains all of
the launch commands to build and debug the project.

If you prefer command line development then you can use the following `bazel` commands
directly:

```sh
bazel build ...
bazel run :format
bazel run :tests
bazel run :tests -c opt
bazel run :benchmarks -c opt
```

Tests and benchmarks are standalone executables and must be run from the repository
root to access test data. Tests are only run for the current host OS, but both Linux
and Windows can run the web tests in their own WebAssembly harness using Node.

To run the targeted web tests with Node a special test command is provided:

```sh
bazel run :tests_web
```

## Creating a release

The SDK packages the component headers and static and shared libraries for independently
built consumers. SDK packaging runs all release gates including optimized tests and format checks.
If everything passes then optimized distributable binaries and a source snapshot are created
for a GitHub release.

The entire workflow is run with a single command. Running it requires a completely clean Git
work tree:

```sh
bazel run :sdk
```

Perimortem is available under the [MIT license](LICENSE).
