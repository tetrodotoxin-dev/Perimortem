// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/filesystem/file.hpp"

#include <errno.h>
#include <stdio.h>

#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/memory/allocator/limits.hpp"
#include "perimortem/memory/managed/bytes.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;

static constexpr Count arena_read_limit =
    Allocator::largest_block_size - Allocator::Arena::arena_alignment;

static auto describe_failure(
    Diagnostics::Message& warning,
    Filesystem::View::Path path,
    Perimortem::Core::View::Bytes operation,
    Perimortem::Core::View::Bytes stage) -> void {
  const auto native = path.get_native().get_view();
  const auto selected = native.slice(0, 512);
  warning << "System::Filesystem::File "_view << operation << " failed. path="_view << selected;
  if (selected.get_size() != native.get_size()) {
    warning << "..."_view;
  }

  warning << " stage="_view << stage;
}

static auto log_failure(
    Filesystem::View::Path path,
    Perimortem::Core::View::Bytes operation,
    Perimortem::Core::View::Bytes stage,
    S32 error) -> void {
  const auto describe = [&](Diagnostics::Message& warning) {
    describe_failure(warning, path, operation, stage);
    warning << " errno="_view << error;
  };

  Diagnostics::Message::write<768>(Diagnostics::Log::Level::Warning, describe);
}

static auto log_size_limit(Filesystem::View::Path path, S64 measured, Count limit) -> void {
  const auto describe = [&](Diagnostics::Message& warning) {
    describe_failure(warning, path, "read"_view, "size"_view);
    warning << " value="_view << measured << " limit="_view << limit;
  };

  Diagnostics::Message::write<768>(Diagnostics::Log::Level::Warning, describe);
}

static auto log_transfer_failure(
    Filesystem::View::Path path,
    Perimortem::Core::View::Bytes operation,
    Count transferred,
    Count expected,
    Bool stream_error,
    Bool end_of_file,
    S32 error) -> void {
  const auto describe = [&](Diagnostics::Message& warning) {
    describe_failure(warning, path, operation, "content"_view);
    warning << " transferred="_view << transferred << " expected="_view << expected;

    const Perimortem::Core::View::Bytes reason = stream_error  ? "stream_error"_view
                                                 : end_of_file ? "eof"_view
                                                               : "short_transfer"_view;
    warning << " reason="_view << reason;

    // EOF and a short transfer can leave errno from an earlier operation.
    // Report it only when stdio also identifies a stream error.
    if (stream_error) {
      warning << " errno="_view << error;
    }
  };

  Diagnostics::Message::write<768>(Diagnostics::Log::Level::Warning, describe);
}

static auto open_read(Filesystem::View::Path path) -> FILE* {
  // Get the path in it's native form. By default we only explicitly support
  // ASCII and UTF-8 paths. On Windows it's up to users to set their codepage to
  // UTF-8 if they need support beyond ASCII. Perimortem doesn't perform
  // constant UTF-16 jumps just to support Windows. Linux is fine since file
  // paths are just some arbitrary byte view already so we can just forward
  // whatever we have.
  const auto native = path.get_native().get_view();
  FILE* file = fopen(Data::cast<const char>(native.get_data()), "rb");

  if (!file) [[unlikely]] {
    log_failure(path, "read"_view, "open"_view, errno);
  }

  return file;
}

static auto close_file(
    FILE* file,
    Filesystem::View::Path path,
    Perimortem::Core::View::Bytes operation) -> Bool {
  // Buffered writes can succeed before the host rejects their final flush.
  // Closure therefore participates in success rather than just cleanup.
  const S32 closed = fclose(file);
  if (closed != 0) [[unlikely]] {
    log_failure(path, operation, "close"_view, errno);
  }

  return closed == 0;
}

static auto read_size(FILE* file, Filesystem::View::Path path, Count limit, Count& size) -> Bool {
  // Size and content come from the same opened stream. A separate Entry query
  // could observe a replacement at this path while this stream still reads
  // the previous file. This still permits concurrent changes to that file.
  const S32 positioned = fseek(file, 0, SEEK_END);
  if (positioned != 0) [[unlikely]] {
    log_failure(path, "read"_view, "seek"_view, errno);
    return False;
  }

#ifdef TOOLCHAIN_WINDOWS

  // Windows long is 32 bits, so use the CRT's 64 bit position for large files.
  const S64 measured = _ftelli64(file);

#else

  const S64 measured = ftell(file);

#endif

  if (measured < 0) [[unlikely]] {
    log_failure(path, "read"_view, "size"_view, errno);
    return False;
  }

  if (Count(measured) > limit) [[unlikely]] {
    log_size_limit(path, measured, limit);
    return False;
  }

  const S32 restored = fseek(file, 0, SEEK_SET);
  if (restored != 0) [[unlikely]] {
    log_failure(path, "read"_view, "seek"_view, errno);
    return False;
  }

  size = Count(measured);
  return True;
}

// A shrinking file fails when the stream cannot fill the supplied buffer,
// so a successful read contains only bytes obtained from the stream.
static auto read_file(FILE* file, Filesystem::View::Path path, Access::Bytes data) -> Bool {
  if (data.is_empty()) {
    return True;
  }

  const CppSize expected = CppSize(data.get_size());
  const CppSize transferred = fread(data.get_data(), 1, expected, file);
  const S32 transfer_error = errno;
  const Bool stream_error = ferror(file) != 0;
  const Bool end_of_file = feof(file) != 0;
  const Bool complete = transferred == expected && !stream_error;
  if (!complete) [[unlikely]] {
    log_transfer_failure(
        path, "read"_view, Count(transferred), Count(expected), stream_error, end_of_file,
        transfer_error);
  }

  return complete;
}

auto Filesystem::File::read(View::Path path) -> Storage::Option<Global::Bytes> {
  FILE* file = open_read(path);
  if (!file) [[unlikely]] {
    return {};
  }

  Count size = 0;
  const Bool sized = read_size(file, path, Allocator::largest_block_size, size);
  if (!sized) {
    close_file(file, path, "read"_view);
    return {};
  }

  Global::Bytes data;
  data.forgetful_resize(size);

  const Bool complete = read_file(file, path, data.get_access());

  const Bool closed = close_file(file, path, "read"_view);
  if (!complete || !closed) {
    return {};
  }

  return Data::take(data);
}

auto Filesystem::File::read(Allocator::Arena& arena, View::Path path)
    -> Storage::Option<Perimortem::Core::View::Bytes> {
  FILE* file = open_read(path);
  if (!file) {
    return {};
  }

  Count size = 0;
  const Bool sized = read_size(file, path, arena_read_limit, size);
  if (!sized) {
    close_file(file, path, "read"_view);
    return {};
  }

  Managed::Bytes data(arena);
  data.forgetful_resize(size);

  const Bool complete = read_file(file, path, data.get_access());

  const Bool closed = close_file(file, path, "read"_view);
  if (!complete || !closed) {
    return {};
  }

  return data.get_view();
}

auto Filesystem::File::write(Perimortem::Core::View::Bytes data, View::Path path) -> Bool {
  const auto native = path.get_native().get_view();

  FILE* file = fopen(Data::cast<const char>(native.get_data()), "wb");

  if (!file) {
    log_failure(path, "write"_view, "open"_view, errno);
    return False;
  }

  Bool written = True;
  if (!data.is_empty()) {
    const CppSize size = CppSize(data.get_size());
    const CppSize transferred = fwrite(data.get_data(), 1, size, file);
    const S32 transfer_error = errno;
    const Bool stream_error = ferror(file) != 0;
    written = transferred == size && !stream_error;
    if (!written) [[unlikely]] {
      log_transfer_failure(
          path, "write"_view, Count(transferred), Count(size), stream_error, False, transfer_error);
    }
  }

  const Bool closed = close_file(file, path, "write"_view);
  return written && closed;
}

auto Filesystem::File::copy(View::Path source, View::Path destination) -> Bool {
  // Retain all source bytes before truncating the destination. This permits
  // copying onto the same file and preserves the destination if reading fails.
  Allocator::Arena arena;
  const auto write_copy = [&](Perimortem::Core::View::Bytes data) -> Bool {
    return write(data, destination);
  };

  const auto failed = []() -> Bool { return False; };

  return read(arena, source).visit(write_copy, failed);
}

auto Filesystem::File::remove(View::Path path) -> Bool {
  const auto native = path.get_native().get_view();

  return ::remove(Data::cast<const char>(native.get_data())) == 0;
}
