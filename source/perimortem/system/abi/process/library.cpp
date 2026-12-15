// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/process/library.h"

#include "perimortem/core/data.hpp"
#include "perimortem/system/process/library.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

class LibraryInputPath final : public Filesystem::View::Path {
 public:
  LibraryInputPath(perimortem_view_bytes native)
      : Filesystem::View::Path(View::Bytes(native.data[0], native.size)) {}
};

template <typename result_type>
static auto library_error(const Thread::Bytes& error, perimortem_resizable_bytes output)
    -> result_type {
  const auto message = error.get_view();
  const Count size = message.get_size();
  const auto storage = output.forgetful_resize(output.context, size);
  if (!storage.data || storage.size != size) {
    return result_type{.error = {}, .kind = PERIMORTEM_PROCESS_LIBRARY_OUTPUT_STORAGE};
  }

  Data::copy(storage.data, message.get_data(), size);

  const auto copied = perimortem_view_bytes(size == 0 ? message.get_data() : storage.data, size);
  return result_type{.error = copied, .kind = PERIMORTEM_PROCESS_LIBRARY_ERROR};
}

auto perimortem_process_library_open(
    perimortem_filesystem_view_path path,
    perimortem_resizable_bytes error_output) -> perimortem_process_library_result {
  if (!path.native.data || path.native.size == 0 || !error_output.resize ||
      !error_output.forgetful_resize || !error_output.get_size || !error_output.clear) {
    return {.error = {}, .kind = PERIMORTEM_PROCESS_LIBRARY_INVALID_ARGUMENT};
  }

  const auto opened = [](const Process::Library& library) {
    return perimortem_process_library_result{
      .value = Data::bit_cast<perimortem_process_library>(library),
      .kind = PERIMORTEM_PROCESS_LIBRARY_VALUE};
  };

  const auto failed = [&](const Thread::Bytes& error) {
    return library_error<perimortem_process_library_result>(error, error_output);
  };

  return Process::Library::open(LibraryInputPath(path.native)).visit(opened, failed);
}

auto perimortem_process_library_symbol(
    perimortem_process_library library,
    perimortem_view_bytes name,
    perimortem_resizable_bytes error_output) -> perimortem_process_library_symbol_result {
  if ((name.size != 0 && !name.data) || !error_output.resize || !error_output.forgetful_resize ||
      !error_output.get_size || !error_output.clear) {
    return {.error = {}, .kind = PERIMORTEM_PROCESS_LIBRARY_INVALID_ARGUMENT};
  }

  const auto found = [](void* address) {
    return perimortem_process_library_symbol_result{
      .value = address, .kind = PERIMORTEM_PROCESS_LIBRARY_VALUE};
  };

  const auto failed = [&](const Thread::Bytes& error) {
    return library_error<perimortem_process_library_symbol_result>(error, error_output);
  };

  const auto key = name.size == 0 ? View::Bytes() : View::Bytes(name.data[0], name.size);
  return Data::bit_cast<Process::Library>(library).symbol(key).visit(found, failed);
}

auto perimortem_process_library_close(perimortem_process_library* library) -> U8 {
  if (!library) {
    return 0;
  }

  auto opened = Data::bit_cast<Process::Library>(*library);
  const Bool closed = opened.close();
  *library = Data::bit_cast<perimortem_process_library>(opened);
  return closed.value;
}
