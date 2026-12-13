// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/diagnostics/log.h"

#include "perimortem/core/diagnostics/log.hpp"

using namespace Perimortem::Core;

static_assert(U8(Diagnostics::Log::Level::Debug) == PERIMORTEM_LOG_DEBUG);
static_assert(U8(Diagnostics::Log::Level::Info) == PERIMORTEM_LOG_INFO);
static_assert(U8(Diagnostics::Log::Level::Warning) == PERIMORTEM_LOG_WARNING);
static_assert(U8(Diagnostics::Log::Level::Error) == PERIMORTEM_LOG_ERROR);
static_assert(U8(Diagnostics::Log::Level::Fatal) == PERIMORTEM_LOG_FATAL);

static constexpr auto to_abi(View::Bytes bytes) -> perimortem_view_bytes {
  return perimortem_view_bytes(bytes.is_empty() ? nullptr : bytes.get_data(), bytes.get_size());
}

static auto to_abi(const Diagnostics::Source& location) -> perimortem_log_source {
  return perimortem_log_source(
      to_abi(location.get_file()), to_abi(location.get_function()), location.get_line(),
      location.get_column());
}

auto perimortem_log_set_sink(
    void (*callback)(void*, U8, perimortem_view_bytes, perimortem_log_source),
    void* context) -> void {
  if (!callback) {
    Diagnostics::Log::set_sink(Diagnostics::Log::Sink());
    return;
  }

  const auto sink = [callback, context](
                        Diagnostics::Log::Level level, View::Bytes message,
                        const Diagnostics::Source& location) {
    callback(context, U8(level), to_abi(message), to_abi(location));
  };

  Diagnostics::Log::set_sink(sink);
}
