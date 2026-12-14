// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/memory/container/bytes.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/callback.hpp"
#include "perimortem/memory/allocator/heap.hpp"
#include "perimortem/memory/allocator/limits.hpp"
#include "perimortem/memory/allocator/managed.hpp"
#include "perimortem/memory/allocator/thread.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;

template <typename allocator_type>
auto Container::Bytes<allocator_type>::append(U8 byte) -> void {
  ensure_capacity(size + 1);
  source_block[size++] = byte;
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::append(U8 byte, Count amount) -> void {
  if (amount == 0) {
    return;
  }

  if (amount > Count::max - size) {
    Diagnostics::Log::fatal("Bytes append exceeds the addressable size."_view);
  }

  ensure_capacity(size + amount);
  Data::set(source_block + size, byte, amount);
  size += amount;
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::concat(View::Bytes view) -> void {
  if (view.is_empty()) {
    return;
  }

  if (view.get_size() > Count::max - size) {
    Diagnostics::Log::fatal("Bytes concatenation exceeds the addressable size."_view);
  }

  const Count required_size = size + view.get_size();
  if (required_size <= capacity) {
    // A View over the current values ends no later than the append destination begins. Those source
    // and destination ranges cannot overlap.
    Data::copy(source_block + size, view.get_data(), view.get_size());
    size = required_size;
    return;
  }

  const Count requested_capacity = get_allocator().next_capacity(capacity, required_size, 32);
  auto allocation = get_allocator().template allocate<U8>(requested_capacity);
  if (size) {
    Data::copy(allocation.get_data(), source_block, size);
  }

  // `ensure_capacity` could release storage addressed by `view`. Build the new block directly and
  // release the old source only after the append completes.
  Data::copy(allocation.get_data() + size, view.get_data(), view.get_size());
  get_allocator().deallocate(Allocation<U8>(source_block, capacity));
  source_block = allocation.get_data();
  capacity = allocation.get_capacity();
  size = required_size;
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::copy(View::Bytes view) -> void {
  if (view.is_empty()) {
    reset();
    return;
  }

  // `view` may address this allocation. Retained storage uses Data::move for overlap, while growth
  // fills the new block before releasing the old source.
  if (view.get_size() <= capacity) {
    Data::move(source_block, view.get_data(), view.get_size());
  } else {
    const Count requested_capacity = get_allocator().next_capacity(capacity, view.get_size(), 32);
    auto allocation = get_allocator().template allocate<U8>(requested_capacity);
    Data::copy(allocation.get_data(), view.get_data(), view.get_size());
    get_allocator().deallocate(Allocation<U8>(source_block, capacity));
    source_block = allocation.get_data();
    capacity = allocation.get_capacity();
  }

  size = view.get_size();
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::set(U8 value) -> void {
  if (!is_empty()) {
    Data::set(source_block, value, size);
  }
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::operator[](Count index) -> Core::Storage::Option<U8&> {
  if (index >= size) {
    return {};
  }

  return source_block[index];
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::slice(Count start, Count size) const -> View::Bytes {
  return get_view().slice(start, size);
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::resize(Count new_size) -> Access::Bytes {
  const Count old_size = size;
  ensure_capacity(new_size == 0 ? Count(1) : new_size);
  if (new_size > old_size) {
    Data::set(source_block + old_size, 0, new_size - old_size);
  }

  size = new_size;
  return Access::Bytes(source_block[0], size);
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::forgetful_resize(Count new_size) -> Access::Bytes {
  const Count required = new_size == 0 ? Count(1) : new_size;
  Count replacement = get_allocator().next_capacity(0, required, 32);
  if constexpr (__is_same(allocator_type, Allocator::Thread)) {
    // Half a block already fits a smaller size class until Bibliotheca reaches its minimum.
    replacement = Math::Scalar::max(replacement, Allocator::smallest_block_size);
  }

  if (required > capacity || (new_size <= (capacity >> 1) && capacity > replacement)) {
    reset();

    const auto allocation = get_allocator().template allocate<U8>(replacement);
    source_block = allocation.get_data();
    capacity = allocation.get_capacity();
  }

  size = new_size;
  return Access::Bytes(source_block[0], size);
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::reframe(S64 start, Count new_size) -> void {
  if (new_size == 0) {
    clear();
    return;
  }

  const Count old_size = size;
  Count source_start = 0;
  Count destination_start = 0;
  if (start < 0) {
    destination_start = Math::Scalar::min(Math::Scalar::magnitude<Count>(start), new_size);
  } else {
    source_start = Math::Scalar::min(Count(start), old_size);
  }

  const Count source_size = old_size - source_start;
  const Count destination_size = new_size - destination_start;
  const Count copied_size = Math::Scalar::min(source_size, destination_size);

  ensure_capacity(new_size);
  if (copied_size) {
    // Move retained values before clearing padding because a negative start can shift source values
    // into the range that becomes leading zeros.
    Data::move(source_block + destination_start, source_block + source_start, copied_size);
  }

  if (destination_start) {
    Data::set(source_block, 0, destination_start);
  }

  const Count trailing_start = destination_start + copied_size;
  if (trailing_start < new_size) {
    Data::set(source_block + trailing_start, 0, new_size - trailing_start);
  }

  size = new_size;
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::operator[](Count index) const
    -> Core::Storage::Option<const U8&> {
  if (index >= size) {
    return {};
  }

  return source_block[index];
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::clear() -> void {
  size = 0;
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::reset() -> void {
  if (source_block) {
    get_allocator().deallocate(Allocation<U8>(source_block, capacity));
  }

  source_block = nullptr;
  size = 0;
  capacity = 0;
}

template <typename allocator_type>
auto Container::Bytes<allocator_type>::ensure_capacity(Count required_size) -> void {
  if (required_size <= capacity) {
    return;
  }

  const Count requested_capacity = get_allocator().next_capacity(capacity, required_size, 32);
  auto allocation = get_allocator().template allocate<U8>(requested_capacity);
  if (source_block) {
    // Only values below the current size belong to the Bytes object. Remaining allocation contents
    // are not copied into replacement storage.
    Data::copy(allocation.get_data(), source_block, size);
    get_allocator().deallocate(Allocation<U8>(source_block, capacity));
  }

  source_block = allocation.get_data();
  capacity = allocation.get_capacity();
}

// Explicit instantiation closes the capability over Perimortem's supported allocators while the
// template implementation remains private to the library.

#ifdef TOOLCHAIN_WINDOWS

// Windows applies dllexport to each declared operation and rejects a second annotation on the
// enclosing specialization.
template class Container::Bytes<Allocator::Thread>;
template class Container::Bytes<Allocator::Heap>;
template class Container::Bytes<Allocator::Managed>;
template class Container::Bytes<Allocator::Callback<U8>>;

#else

// ELF needs default visibility on the complete specialization to publish the instantiated
// operations from a library built with hidden visibility.
template class EXPORTED(PERIMORTEM) Container::Bytes<Allocator::Thread>;
template class EXPORTED(PERIMORTEM) Container::Bytes<Allocator::Heap>;
template class EXPORTED(PERIMORTEM) Container::Bytes<Allocator::Managed>;
template class EXPORTED(PERIMORTEM) Container::Bytes<Allocator::Callback<U8>>;

#endif
