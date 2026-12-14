// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/synchronization/mutex.h"

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/synchronization/mutex.hpp"

using namespace Perimortem::Core;

static_assert(sizeof(perimortem_mutex) == sizeof(Synchronization::Mutex));
static_assert(alignof(perimortem_mutex) == alignof(Synchronization::Mutex));

static auto get_mutex(perimortem_mutex& mutex) -> Synchronization::Mutex& {
  void* storage = mutex.storage;
  return *__builtin_launder(Data::cast<Synchronization::Mutex>(storage));
}

auto perimortem_mutex_initialize(perimortem_mutex* mutex) -> void {
  Toolchain::Memory::Lifetime::construct<Synchronization::Mutex>(mutex->storage);
}

auto perimortem_mutex_lock(perimortem_mutex* mutex) -> void {
  get_mutex(*mutex).lock();
}

auto perimortem_mutex_unlock(perimortem_mutex* mutex) -> void {
  get_mutex(*mutex).unlock();
}

auto perimortem_mutex_destroy(perimortem_mutex* mutex) -> void {
  get_mutex(*mutex).~Mutex();
}
