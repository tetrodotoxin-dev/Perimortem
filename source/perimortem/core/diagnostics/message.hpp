// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/source.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/textual.hpp"

namespace Perimortem::Core::Diagnostics {
// Message builds and logs diagnostic text when the requested level is at or above the
// thread's minimum and a sink is set. `write` calls the callback once with a writer
// valid for that call. Put diagnostic-only work inside the callback so filtering skips it.
//
// The caller sets the stack buffer capacity. A write that exceeds it logs a clipping
// diagnostic at Error before submitting any text that fit. Fatal terminates even
// when the thread has no sink.
class Message {
 public:
  template <Count capacity, typename callback_type>
  static auto
      write(Log::Level level, callback_type&& callback, const Source& location = Source::current())
          -> void {
    const auto sink = level >= Log::get_level() ? Log::get_sink() : nullptr;
    if (!sink) {
      if (level == Log::Level::Fatal) {
        Log::fatal(View::Bytes(), location);
      }

      return;
    }

    write_enabled<capacity>(level, callback, location);
  }

  Message(const Message&) = delete;
  Message(Message&&) = delete;
  auto operator=(const Message&) -> Message& = delete;
  auto operator=(Message&&) -> Message& = delete;

  auto operator<<(View::Bytes value) -> Message& {
    const Count remaining = writer.get_size() - writer.get_location();
    const Count selected = value.get_size() < remaining ? value.get_size() : remaining;
    writer << value.slice(0, selected);
    if (selected != value.get_size()) {
      writer << value.slice(selected);
    }

    return *this;
  }

  template <typename value_type>
  auto operator<<(const value_type& value) -> Message& {
    writer << value;
    return *this;
  }

 private:
  Message(Access::Bytes storage) : writer(storage) {}

  // Keep the buffer in the called function so a filtered write uses no message storage.
  template <Count capacity, typename callback_type>
  [[clang::noinline]] static auto
      write_enabled(Log::Level level, callback_type& callback, const Source& location) -> void {
    Storage::Bytes<capacity> storage;
    Message message(storage.get_access());
    callback(message);

    const Bool clipped = !message.writer.is_valid();
    if (clipped) {
      const Bool level_enabled = level >= Log::get_level();
      constexpr auto notice =
          "Diagnostics::Message clipped a diagnostic because its "
          "inline capacity was exhausted. Increase the Message capacity."_view;
      if (level_enabled) {
        Log::error(notice, location);
      }
    }

    const View::Bytes payload = message.writer;
    if (payload.is_empty() && level != Log::Level::Fatal) {
      return;
    }

    Log::log(level, payload, location);
  }

  Writer::Textual writer;
};

}  // namespace Perimortem::Core::Diagnostics
