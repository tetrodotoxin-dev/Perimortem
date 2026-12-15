// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/filesystem/directory.h"

#include "perimortem/system/filesystem/directory.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

static_assert(alignof(Filesystem::Entry) == 8);
static_assert(sizeof(Filesystem::Entry) == sizeof(perimortem_filesystem_entry));
static_assert(
    U8(Filesystem::Directory::Error::HostError) == PERIMORTEM_FILESYSTEM_DIRECTORY_HOST_ERROR);
static_assert(
    U8(Filesystem::Directory::Error::UnsupportedHost) ==
    PERIMORTEM_FILESYSTEM_DIRECTORY_UNSUPPORTED_HOST);
static_assert(
    U8(Filesystem::Directory::Error::InvalidName) == PERIMORTEM_FILESYSTEM_DIRECTORY_INVALID_NAME);
static_assert(
    U8(Filesystem::Directory::Error::OutputStorage) ==
    PERIMORTEM_FILESYSTEM_DIRECTORY_OUTPUT_STORAGE);
static_assert(
    U8(Filesystem::Directory::Error::InvalidArgument) ==
    PERIMORTEM_FILESYSTEM_DIRECTORY_INVALID_ARGUMENT);

class DirectoryInputPath final : public Filesystem::View::Path {
 public:
  DirectoryInputPath(perimortem_filesystem_view_path path)
      : Filesystem::View::Path(View::Bytes(path.native.data[0], path.native.size)) {}
};

static auto resize(void* context, Count size) -> Storage::Option<Access::Bytes> {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  const auto bytes = output.resize(output.context, size);
  if (!bytes.data) {
    return {};
  }

  return Access::Bytes(*bytes.data, bytes.size);
}

static auto forgetful_resize(void* context, Count size) -> Storage::Option<Access::Bytes> {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  const auto bytes = output.forgetful_resize(output.context, size);
  if (!bytes.data) {
    return {};
  }

  return Access::Bytes(*bytes.data, bytes.size);
}

static auto clear(void* context) -> void {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  output.clear(output.context);
}

static auto get_size(const void* context) -> Count {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  return output.get_size(output.context);
}

auto perimortem_filesystem_directory_create(perimortem_filesystem_view_path path) -> U8 {
  if (!path.native.data || path.native.size == 0) {
    return 0;
  }

  return Filesystem::Directory::create(DirectoryInputPath(path)).value;
}

auto perimortem_filesystem_directory_open_or_create(perimortem_filesystem_view_path path) -> U8 {
  if (!path.native.data || path.native.size == 0) {
    return 0;
  }

  return Filesystem::Directory::open_or_create(DirectoryInputPath(path)).value;
}

auto perimortem_filesystem_directory_remove(perimortem_filesystem_view_path path) -> U8 {
  if (!path.native.data || path.native.size == 0) {
    return 1;
  }

  return Filesystem::Directory::remove(DirectoryInputPath(path)) ? 0 : 1;
}

auto perimortem_filesystem_directory_list(
    perimortem_filesystem_view_path path,
    perimortem_resizable_bytes output) -> perimortem_filesystem_directory_result {
  const auto failed = [](Filesystem::Directory::Error error) {
    return perimortem_filesystem_directory_result{
      .error = U8(error), .kind = PERIMORTEM_FILESYSTEM_DIRECTORY_ERROR};
  };

  if (!path.native.data || path.native.size == 0 || !output.resize || !output.forgetful_resize ||
      !output.get_size || !output.clear) {
    return failed(Filesystem::Directory::Error::InvalidArgument);
  }

  const Container::Resizable<Access::Bytes> storage(
      &output, resize, forgetful_resize, get_size, clear);
  const auto listed = [](const Filesystem::Entry& entry) {
    return perimortem_filesystem_directory_result{
      .value = Data::bit_cast<perimortem_filesystem_entry>(entry),
      .kind = PERIMORTEM_FILESYSTEM_DIRECTORY_VALUE};
  };

  return Filesystem::Directory::list(DirectoryInputPath(path), storage).visit(listed, failed);
}
