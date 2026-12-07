// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/algorithm/hash.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/allocation.hpp"

namespace Perimortem::Memory::Container {

// Bytes stores contiguous mutable bytes with independent size and capacity.
// Its allocator selects storage and growth while range and copying operations
// share one compiled implementation.
//
// Default construction reserves no storage. Views and writable Access describe
// the current bytes without allocating or changing size. An unreserved Bytes
// supplies empty Access with a null pointer. Retained capacity can supply an
// empty Access with its existing storage address.
//
// `clear()` retains capacity for reuse. `reset()` detaches the allocation. Its
// allocator determines when that storage is reclaimed. Thread, Heap and
// Managed are explicitly instantiated in the CPP file so consumers reuse the
// library's compiled byte operations.
template <typename allocator_type>
class Bytes : private allocator_type {
 public:
  auto operator==(const Bytes& rhs) const -> Bool {
    return get_view() == rhs.get_view();
  }

  auto operator==(const Core::View::Bytes& rhs) const -> Bool {
    return get_view() == rhs;
  }

  constexpr operator Core::View::Bytes() const { return get_view(); }

  EXPORTED(PERIMORTEM) auto append(U8 byte) -> void;
  EXPORTED(PERIMORTEM) auto append(U8 byte, Count amount) -> void;

  // Appends the values in `view` to this Bytes object. The source may refer to
  // the current allocation because growth finishes copying it before releasing
  // that allocation.
  EXPORTED(PERIMORTEM) auto concat(Core::View::Bytes view) -> void;

  // Replaces the current values with a copy. The source may overlap the current
  // allocation because replacement keeps those values valid until copying ends.
  EXPORTED(PERIMORTEM) auto copy(Core::View::Bytes view) -> void;

  // Changes size while preserving values that remain within the new range.
  // Growth within the current capacity does not allocate. Every added value is
  // initialized to zero. Shrinking, including to zero, neither allocates nor
  // releases storage so repeated stack operations can reuse the capacity.
  EXPORTED(PERIMORTEM) auto resize(Count new_size) -> void;

  // Changes size without preserving current values. The allocation is reused
  // only when the requested size is greater than half capacity and does not
  // exceed capacity. Every other nonzero size resets the Bytes object before
  // asking its allocator for replacement capacity, avoiding a copy and allowing
  // the allocator to select storage for the new size.
  //
  // A requested size of zero sets the Bytes object to its empty representation.
  // Repeating that request does not change its state. Reclaiming the underlying
  // storage remains a allocator decision. New values have unspecified state and
  // must be completely overwritten before they are read.
  EXPORTED(PERIMORTEM) auto forgetful_resize(Count new_size) -> void;

  // Destructively slices and extends the stored values. A positive `start`
  // removes values from the front, while a negative `start` shifts them right.
  // Either shift moves retained values at O(n) cost. Positions introduced by
  // shifting or extension are initialized to zero.
  //
  // A reframe is allocation free unless the newly requested size is larger than
  // the current capacity.
  EXPORTED(PERIMORTEM) auto reframe(S64 start, Count new_size) -> void;

  // Returns the byte at `index`, or None when the index is outside the current
  // size. The returned reference remains current until an operation changes
  // the size or replaces the allocation.
  EXPORTED(PERIMORTEM) auto operator[](Count index)
      -> Core::Storage::Option<U8&>;
  EXPORTED(PERIMORTEM) auto operator[](Count index) const
      -> Core::Storage::Option<const U8&>;
  // Writes `value` to every value within the current size. The size bounds this
  // safe `memset` operation, so no separate byte count is accepted.
  EXPORTED(PERIMORTEM) auto set(U8 value) -> void;
  EXPORTED(PERIMORTEM) auto slice(Count start, Count size) const
      -> Core::View::Bytes;

  constexpr auto get_size() const -> Count { return size; }
  constexpr auto get_capacity() const -> Count { return capacity; }
  constexpr auto get_view() const -> Core::View::Bytes {
    if (is_empty()) {
      return Core::View::Bytes();
    }

    return Core::View::Bytes(source_block[0], size);
  }

  // Observes writable values without allocating or changing capacity. Zero
  // capacity supplies empty Access. Retained storage also supplies empty Access
  // after clear() without constructing a value.
  constexpr auto get_access() -> Core::Access::Bytes {
    return Core::Access::Bytes(source_block, size);
  }

  auto hash() const -> U64 {
    return Core::Algorithm::Hash(get_view()).get_value();
  }

  constexpr auto is_empty() const -> Bool { return size == 0; }

  EXPORTED(PERIMORTEM) auto clear() -> void;
  EXPORTED(PERIMORTEM) auto reset() -> void;
  EXPORTED(PERIMORTEM) auto ensure_capacity(Count required_size) -> void;

 protected:
  constexpr Bytes() = default;
  // Explicit construction keeps an allocator argument from silently creating
  // an independent container with its own storage.
  constexpr explicit Bytes(allocator_type allocator)
      : allocator_type(Core::Data::take(allocator)) {}

  constexpr ~Bytes() {
    if (source_block) {
      get_allocator().deallocate(Allocation<U8>(source_block, capacity));
    }
  }

  constexpr auto take(Bytes&& rhs) -> void {
    source_block = rhs.source_block;
    size = rhs.size;
    capacity = rhs.capacity;
    rhs.source_block = nullptr;
    rhs.size = 0;
    rhs.capacity = 0;
  }

  constexpr auto get_allocator() -> allocator_type& { return *this; }
  constexpr auto get_allocator() const -> const allocator_type& {
    return *this;
  }

 private:
  U8* source_block = nullptr;
  Count size = 0;
  Count capacity = 0;
};

}  // namespace Perimortem::Memory::Container
