// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/toolchain.hpp"

namespace Perimortem::Core::Diagnostics {
// Time uses the host's monotonic clock to order local events and measure elapsed time. Each sample
// counts nanoseconds from an origin chosen by the host. Wall clock adjustments leave that timeline
// alone, and consecutive samples can tie.
//
// Use samples within the current run. Store elapsed durations when timing data needs to survive
// a restart, since a duration doesn't depend on the clock's origin.
class Time {
 public:
  // Duration stores the absolute nanosecond distance between two monotonic
  // positions. Conversions preserve fractional units instead of truncating
  // subsecond precision.
  class Duration {
   public:
    constexpr Duration(U64 nanoseconds) : nanosecond_delta(nanoseconds) {}

    constexpr auto convert_to_nanoseconds() const -> U64 { return nanosecond_delta; }

    constexpr auto convert_to_microseconds() const -> R64 {
      return nanosecond_delta / R64(1'000.0);
    }

    constexpr auto convert_to_milliseconds() const -> R64 {
      return nanosecond_delta / R64(1'000'000.0);
    }

    constexpr auto convert_to_seconds() const -> R64 {
      return nanosecond_delta / R64(1'000'000'000.0);
    }

   private:
    U64 nanosecond_delta;
  };

  constexpr Time() = default;

  // Restores a position measured in nanoseconds from the same clock origin as `now()`.
  static constexpr auto from_nanoseconds(U64 nanoseconds) -> Time { return Time(nanoseconds); }

  // Samples the host clock in nanoseconds. The host controls the clock's resolution and whether
  // it advances while the system is suspended.
  static EXPORTED(PERIMORTEM) auto now() -> Time;

  // Returns the sample taken when Perimortem initializes. The diagnostic log uses it as the shared
  // origin for elapsed timestamps across threads.
  static EXPORTED(PERIMORTEM) auto boot() -> Time;

  constexpr auto operator==(const Time& rhs) const -> Bool {
    return nanoseconds == rhs.nanoseconds;
  }

  constexpr auto operator<(const Time& rhs) const -> Bool { return nanoseconds < rhs.nanoseconds; }

  constexpr auto get_nanoseconds() const -> U64 { return nanoseconds; }

  // Returns the absolute distance between two positions on the same host clock. The explicit
  // endpoint lets multiple measurements reuse the same sample.
  constexpr auto measure(const Time& endpoint) const -> Duration {
    if (nanoseconds < endpoint.nanoseconds) {
      return Duration(endpoint.nanoseconds - nanoseconds);
    }

    return Duration(nanoseconds - endpoint.nanoseconds);
  }

 private:
  constexpr Time(U64 nanoseconds) : nanoseconds(nanoseconds) {}

  U64 nanoseconds = 0;
};

}  // namespace Perimortem::Core::Diagnostics
