// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/toolchain.hpp"

namespace Perimortem::Core::Synchronization {
// Mutex serializes one critical section among threads in the same process. Fixed opaque storage
// keeps host synchronization declarations out of the public interface without requiring an
// allocation. Acquisition can block until the current lock is released. Recursive acquisition and
// fairness are not promised. Destruction requires every lock and concurrent attempt to have ended.
class Mutex {
 public:
  // Lock acquires one Mutex for its complete lifetime. Leaving the enclosing scope releases the
  // critical section on every control flow path.
  class Lock {
   public:
    // Implicit conversion would hide lock acquisition at a call site. Construction must visibly
    // mark where the serialized scope begins.
    explicit EXPORTED(PERIMORTEM) Lock(Mutex& mutex);
    EXPORTED(PERIMORTEM) ~Lock();

    Lock(const Lock&) = delete;
    Lock(Lock&&) = delete;
    auto operator=(const Lock&) -> Lock& = delete;
    auto operator=(Lock&&) -> Lock& = delete;

   private:
    Mutex& mutex;
  };

  EXPORTED(PERIMORTEM) Mutex();
  EXPORTED(PERIMORTEM) ~Mutex();

  Mutex(const Mutex&) = delete;
  Mutex(Mutex&&) = delete;
  auto operator=(const Mutex&) -> Mutex& = delete;
  auto operator=(Mutex&&) -> Mutex& = delete;

  // Acquires the Mutex on the calling thread. Pair each acquisition with unlock on that thread.
  EXPORTED(PERIMORTEM) auto lock() -> void;

  // Releases the calling thread's acquisition.
  EXPORTED(PERIMORTEM) auto unlock() -> void;

 private:
  alignas(16) U8 implementation[64] = {};
};

}  // namespace Perimortem::Core::Synchronization
