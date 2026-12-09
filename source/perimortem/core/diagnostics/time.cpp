// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/diagnostics/time.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <profileapi.h>
#include <sdkddkver.h>

#else

#include <time.h>

#endif

using namespace Perimortem::Core;

constexpr Count nanoseconds_per_second = Count(1'000'000'000);

// One sample shared by the module gives every diagnostic thread the same
// elapsed origin instead of starting a new timeline when each thread first
// logs.
const Diagnostics::Time boot_time = Diagnostics::Time::now();

auto Diagnostics::Time::now() -> Diagnostics::Time {

#ifdef TOOLCHAIN_WINDOWS

  // Windows documents that performance frequency "is fixed at system boot and
  // is consistent across all processors."
  //
  // Run a single static check to get the value once and then cache it across
  // threads.
  auto callback = []() {
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    return U64(frequency.QuadPart);
  };

  static U64 tick_rate = callback();

  // Scale the whole seconds and remaining ticks separately. Multiplying the
  // complete performance counter by one billion would overflow after a long
  // host uptime even when the final nanosecond position remains representable.
  LARGE_INTEGER counter;
  QueryPerformanceCounter(&counter);

  const U64 ticks = U64(counter.QuadPart);
  return from_nanoseconds(
      ticks / tick_rate * nanoseconds_per_second +
      ticks % tick_rate * nanoseconds_per_second / tick_rate);

#else

  timespec stamp;
  clock_gettime(CLOCK_MONOTONIC, &stamp);
  return from_nanoseconds(U64(stamp.tv_sec) * nanoseconds_per_second + U64(stamp.tv_nsec));

#endif
}

auto Diagnostics::Time::boot() -> Diagnostics::Time {
  return boot_time;
}
