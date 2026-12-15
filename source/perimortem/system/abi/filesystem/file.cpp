// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/filesystem/file.h"

#include "perimortem/system/filesystem/file.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

class FileInputPath final : public Filesystem::View::Path {
 public:
  FileInputPath(perimortem_filesystem_view_path path)
      : Filesystem::View::Path(View::Bytes(path.native.data[0], path.native.size)) {}
};

static auto has_path(perimortem_filesystem_view_path path) -> Bool {
  return path.native.data && path.native.size != 0;
}

auto perimortem_filesystem_file_read(
    perimortem_filesystem_view_path path,
    perimortem_resizable_bytes output) -> perimortem_option_view_bytes {
  const auto failed = [] { return perimortem_option_view_bytes(); };

  const Bool valid_path = has_path(path);

  if (!valid_path || !output.resize || !output.forgetful_resize || !output.get_size ||
      !output.clear) {
    return failed();
  }

  const auto resize = [](void* context, Count size) -> Storage::Option<Access::Bytes> {
    const auto& storage = *Data::cast<perimortem_resizable_bytes>(context);
    const auto bytes = storage.resize(storage.context, size);
    if (!bytes.data) {
      return {};
    }

    return Access::Bytes(*bytes.data, bytes.size);
  };

  const auto forgetful_resize = [](void* context, Count size) -> Storage::Option<Access::Bytes> {
    const auto& storage = *Data::cast<perimortem_resizable_bytes>(context);
    const auto bytes = storage.forgetful_resize(storage.context, size);
    if (!bytes.data) {
      return {};
    }

    return Access::Bytes(*bytes.data, bytes.size);
  };

  const auto get_size = [](const void* context) -> Count {
    const auto& storage = *Data::cast<perimortem_resizable_bytes>(context);
    return storage.get_size(storage.context);
  };

  const auto clear = [](void* context) {
    const auto& storage = *Data::cast<perimortem_resizable_bytes>(context);
    storage.clear(storage.context);
  };

  const auto read = [](View::Bytes bytes) {
    return perimortem_option_view_bytes(bytes.get_data(), bytes.get_size());
  };

  const Container::Resizable<Access::Bytes> storage(
      &output, resize, forgetful_resize, get_size, clear);
  return Filesystem::File::read(FileInputPath(path), storage).visit(read, failed);
}

static auto has_data(perimortem_view_bytes data) -> Bool {
  return data.data || data.size == 0;
}

static auto view_data(perimortem_view_bytes data) -> View::Bytes {
  return data.size == 0 ? View::Bytes() : View::Bytes(data.data[0], data.size);
}

auto perimortem_filesystem_file_write(
    perimortem_view_bytes data,
    perimortem_filesystem_view_path path) -> U8 {
  const Bool valid_path = has_path(path);
  const Bool valid_data = has_data(data);
  if (!valid_path || !valid_data) {
    return 0;
  }

  return Filesystem::File::write(view_data(data), FileInputPath(path)).value;
}

auto perimortem_filesystem_file_append(
    perimortem_view_bytes data,
    perimortem_filesystem_view_path path) -> U8 {
  const Bool valid_path = has_path(path);
  const Bool valid_data = has_data(data);
  if (!valid_path || !valid_data) {
    return 0;
  }

  return Filesystem::File::append(view_data(data), FileInputPath(path)).value;
}

auto perimortem_filesystem_file_copy(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination) -> U8 {
  const Bool has_source = has_path(source);
  const Bool has_destination = has_path(destination);
  if (!has_source || !has_destination) {
    return 0;
  }

  return Filesystem::File::copy(FileInputPath(source), FileInputPath(destination)).value;
}

auto perimortem_filesystem_file_remove(perimortem_filesystem_view_path path) -> U8 {
  if (!has_path(path)) {
    return 0;
  }

  return Filesystem::File::remove(FileInputPath(path)).value;
}
