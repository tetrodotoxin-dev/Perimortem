// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/algorithm/hash.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocation.hpp"

namespace Perimortem::Memory::Container {
// Set provides unordered membership testing for unique keys. Its allocator supplies storage and
// controls the lifetime of stored keys.
//
// Each key must maintain the hash and equality characteristics it had when it was inserted for its
// complete lifetime in the Set. Changing either characteristic through external state is undefined
// behavior because lookup follows the stored control hash. Set treats every stored key as constant.
// Updating a key requires removing it and inserting the replacement.
//
// `get_capacity()` reports the total number of keys the Set can hold before crossing the maximum
// load. The 90% maximum load belongs to the container capability, so every allocator derives the
// same internal bucket count. Calling `ensure_capacity(get_capacity())` never reallocates. The high
// control bit records occupancy, leaving 31 bits for a power of two bucket index. A capacity
// requiring more than 2^31 buckets terminates instead of wrapping that index. The first nonzero
// capacity request allocates 16 buckets and later growth doubles the bucket count.
//
// The empty representation reserves no storage. Allocators supply aligned allocate and deallocate
// operations together with construct, relocate, destroy and replace for stored values. The
// container owns the table layout.
template <typename key_type, typename allocator_type>
class Set : private allocator_type {
  static constexpr Count allocation_alignment = alignof(key_type) > alignof(U32) ? alignof(key_type)
                                                                                 : alignof(U32);

 public:
  auto ensure_capacity(Count requested_capacity) -> void {
    constexpr U32 initial_bucket_count = 16;

    if (requested_capacity == 0) {
      return;
    }

    if (requested_capacity <= capacity_for_bucket_count(bucket_count)) {
      return;
    }

    U32 requested_buckets = bucket_count == 0 ? initial_bucket_count : bucket_count;
    while (requested_capacity > capacity_for_bucket_count(requested_buckets)) {
      if (requested_buckets == U32(1) << 31) {
        __builtin_trap();
      }

      requested_buckets <<= 1;
    }

    grow(requested_buckets);
  }

  // Inserts a missing key and returns True. An existing key leaves the Set unchanged and returns
  // False.
  auto insert(const key_type& key) -> Bool
    requires(__is_constructible(key_type, const key_type&))
  {
    const auto copy_key = [&key] { return key_type(key); };

    return insert_key(key, copy_key);
  }

  // Move constructs a missing key in the Set. Duplicate detection completes before the move, so an
  // existing key leaves the supplied key unchanged and returns False. When the key is missing, the
  // operation moves the supplied key into the Set and returns True.
  auto insert(key_type&& key) -> Bool
    requires(__is_constructible(key_type, key_type &&))
  {
    const auto move_key = [&key] { return key_type(Core::Data::take(key)); };

    return insert_key(key, move_key);
  }

  // Removal marks its bucket as a sentinel so later probes continue to keys displaced by the
  // removed key. A missing key returns False.
  auto remove(const key_type& key) -> Bool {
    const auto erase = [this](Count bucket) {
      get_allocator().destroy(keys + bucket, 1);
      mark_sentinel(bucket);
      size--;
      return True;
    };

    const auto missing = [] { return False; };

    return find_key(key).visit(erase, missing);
  }

  // Removes every current key while retaining table capacity for reuse. `reset()` returns the Set
  // to its empty representation when retained capacity is no longer useful.
  auto clear() -> void {
    if (!hashes) {
      return;
    }

    for (Count bucket = 0; bucket < bucket_count; bucket++) {
      if (is_occupied(hashes[bucket])) {
        get_allocator().destroy(keys + bucket, 1);
      }

      hashes[bucket] = 0;
    }

    size = 0;
    active_buckets = 0;
  }

  // Returns the Set to its empty representation. The allocator decides when storage detached by
  // this operation can be reclaimed.
  auto reset() -> void { reset_storage(); }

  // The returned reference designates the stored key until a call to `ensure_capacity()`,
  // `insert()`, `remove()`, `clear()`, or `reset()`.
  auto find(const key_type& key) const -> Core::Storage::Option<const key_type&> {
    const auto selected = [this](Count bucket) -> Core::Storage::Option<const key_type&> {
      return keys[bucket];
    };

    const auto missing = [] { return Core::Storage::Option<const key_type&>(); };

    return find_key(key).visit(selected, missing);
  }

  auto contains(const key_type& key) const -> Bool { return bool(find(key)); }

  // Visits every current key in unspecified order. The visitor receives each key as
  // `const key_type&`, preventing mutation that would invalidate its stored control hash. A
  // structural Set operation ends the supplied reference. If the visitor performs one, the
  // remaining traversal may skip or revisit keys in the resulting table.
  template <typename visitor_type>
  auto visit(visitor_type visitor) const -> void {
    for (Count bucket = 0; bucket < bucket_count; bucket++) {
      if (is_occupied(hashes[bucket])) {
        const key_type& key = keys[bucket];
        visitor(key);
      }
    }
  }

  constexpr auto get_size() const -> Count { return size; }

  constexpr auto get_capacity() const -> Count { return capacity_for_bucket_count(bucket_count); }

  constexpr auto is_empty() const -> Bool { return size == 0; }

 protected:
  constexpr Set() = default;

  // Explicit construction keeps an allocator argument from silently creating an independent
  // container with its own storage.

  constexpr explicit Set(allocator_type allocator) : allocator_type(Core::Data::take(allocator)) {}

  Set(const Set&) = delete;
  Set(Set&&) = delete;

  auto operator=(const Set&) -> Set& = delete;
  auto operator=(Set&&) -> Set& = delete;
  constexpr ~Set() { reset_storage(); }

  auto copy_from(const Set& rhs) -> void
    requires(__is_constructible(key_type, const key_type&))
  {
    if (rhs.size == 0) {
      reset_storage();
      return;
    }

    ensure_capacity(rhs.size);
    for (Count bucket = 0; bucket < rhs.bucket_count; bucket++) {
      if (is_occupied(rhs.hashes[bucket])) {
        insert(rhs.keys[bucket]);
      }
    }
  }

  constexpr auto take(Set&& rhs) -> void {
    hashes = rhs.hashes;
    keys = rhs.keys;
    allocation_capacity = rhs.allocation_capacity;
    bucket_count = rhs.bucket_count;
    active_buckets = rhs.active_buckets;
    size = rhs.size;
    rhs.hashes = nullptr;
    rhs.keys = nullptr;
    rhs.allocation_capacity = 0;
    rhs.bucket_count = 0;
    rhs.active_buckets = 0;
    rhs.size = 0;
  }

  auto reset_storage() -> void {
    clear();
    get_allocator().template deallocate<allocation_alignment>(
        Allocation<U8>(Core::Data::cast<U8>(hashes), allocation_capacity));
    hashes = nullptr;
    keys = nullptr;
    allocation_capacity = 0;
    bucket_count = 0;
    active_buckets = 0;
  }

  static constexpr auto allocation_size(Count capacity) -> Count {
    const Count offset = key_offset(capacity);
    constexpr Count maximum_size = Count::max;
    if (offset == maximum_size || capacity > (maximum_size - offset) / sizeof(key_type)) {
      return maximum_size;
    }

    return offset + sizeof(key_type) * capacity;
  }

  constexpr auto get_allocator() -> allocator_type& { return *this; }

  constexpr auto get_allocator() const -> const allocator_type& { return *this; }

 private:
  static constexpr auto capacity_for_bucket_count(U32 count) -> Count {
    return Count(count) - count / 10 - (count % 10 != 0);
  }

  constexpr auto requires_rehash() const -> Bool {
    // Sentinels from removals count toward the load so missing key probes still reach an empty
    // control. Rehashing recovers the space they occupy.
    return Count(active_buckets) * 10 > Count(bucket_count) * 9;
  }

  template <typename factory_type>
  auto insert_key(const key_type& key, factory_type factory) -> Bool {
    if (bucket_count == 0) {
      ensure_capacity(1);
    }

    const U32 hash = get_hash(key);
    const auto probe = probe_key(key, hash);
    if (probe.found) {
      return False;
    }

    construct_key(probe.bucket, hash, Core::Data::take(factory));
    if (requires_rehash()) {
      U32 requested_buckets = bucket_count;
      if (Count(size) * 10 > Count(bucket_count) * 9) {
        if (requested_buckets == U32(1) << 31) {
          __builtin_trap();
        }

        requested_buckets <<= 1;
      }

      grow(requested_buckets);
    }

    return True;
  }

  template <typename factory_type>
  auto construct_key(Count bucket, U32 hash, factory_type factory) -> void {
    // Reusing a sentinel does not consume another terminating empty control.
    const Bool activates_bucket = hashes[bucket] == 0;
    get_allocator().construct(keys + bucket, Core::Data::take(factory));
    hashes[bucket] = mark_occupied(hash);
    size++;
    if (activates_bucket) {
      active_buckets++;
    }
  }

  auto relocate_key(key_type* destination, key_type& source) -> void {
    // Byte copying begins the lifetime of a trivial key in raw table storage without adding
    // constructor overhead to scalar rehashing. Nontrivial keys delegate their lifetime transition
    // to the allocator.
    if constexpr (__is_trivially_copyable(key_type)) {
      Core::Data::copy(Core::Data::cast<U8>(destination), &source);
    } else {
      get_allocator().relocate(destination, source);
    }
  }

  class Probe {
   public:
    Count bucket;
    Bool found;
  };

  auto find_key(const key_type& key) const -> Core::Storage::Option<Count> {
    if (bucket_count == 0) {
      return {};
    }

    const auto probe = probe_key(key, get_hash(key));
    if (probe.found) {
      return probe.bucket;
    }

    return {};
  }

  auto probe_key(const key_type& key, U32 hash) const -> Probe {
    const U32 control_hash = mark_occupied(hash);
    Count bucket = compute_bucket_index(hash);
    Core::Storage::Option<Count> first_sentinel;

    // A sentinel can accept insertion, but lookup must continue in case the key appears later in
    // the probe chain. A genuinely empty bucket terminates the search and returns the earliest
    // reusable position.
    while (True) {
      const U32 stored_hash = hashes[bucket];
      if (stored_hash == 0) {
        const auto selected = [](Count index) { return index; };

        const auto missing = [bucket] { return bucket; };

        return Probe(first_sentinel.visit(selected, missing), False);
      }

      const Bool occupied = is_occupied(stored_hash);
      if (occupied && stored_hash == control_hash && keys[bucket] == key) {
        return Probe(bucket, True);
      }

      if (!occupied && !first_sentinel) {
        first_sentinel = bucket;
      }

      bucket = (bucket + 1) & (bucket_count - 1);
    }
  }

  auto grow(U32 new_bucket_count) -> void {
    // Contiguous control hashes reject most probes before loading a key. Sharing their allocation
    // with the aligned keys keeps table growth and release to one allocator operation each.
    U32* old_hashes = hashes;
    key_type* old_keys = keys;
    const Count old_capacity = allocation_capacity;
    const U32 old_bucket_count = bucket_count;

    auto allocation = get_allocator().template allocate<U8, allocation_alignment>(
        allocation_size(new_bucket_count));
    hashes = Core::Data::cast<U32>(allocation.get_data());
    keys = Core::Data::cast<key_type>(allocation.get_data() + key_offset(new_bucket_count));
    allocation_capacity = allocation.get_capacity();
    bucket_count = new_bucket_count;
    active_buckets = 0;
    size = 0;
    for (Count bucket = 0; bucket < bucket_count; bucket++) {
      hashes[bucket] = 0;
    }

    for (Count bucket = 0; bucket < old_bucket_count; bucket++) {
      if (!is_occupied(old_hashes[bucket])) {
        continue;
      }

      const Count destination = probe_key(old_keys[bucket], old_hashes[bucket]).bucket;
      relocate_key(keys + destination, old_keys[bucket]);
      hashes[destination] = old_hashes[bucket];
      active_buckets++;
      size++;
      get_allocator().destroy(old_keys + bucket, 1);
    }

    get_allocator().template deallocate<allocation_alignment>(
        Allocation<U8>(Core::Data::cast<U8>(old_hashes), old_capacity));
  }

  static constexpr auto key_offset(Count capacity) -> Count {
    if (capacity > Count::max / sizeof(U32)) {
      return Count::max;
    }

    const Count controls = sizeof(U32) * capacity;
    if (controls > Count::max - (alignof(key_type) - 1)) {
      return Count::max;
    }

    return Core::Data::align<alignof(key_type)>(controls);
  }

  constexpr auto compute_bucket_index(U32 hash) const -> Count {
    return Count(hash & (bucket_count - 1));
  }

  static constexpr auto mark_occupied(U32 hash) -> U32 { return hash | U32(0x80000000); }

  constexpr auto mark_sentinel(Count bucket) -> void { hashes[bucket] = U32(0x7FFFFFFF); }

  static constexpr auto is_occupied(U32 hash) -> Bool { return (hash & U32(0x80000000)) != 0; }

  static auto get_hash(const key_type& key) -> U32 {
    return U32(Core::Algorithm::Hash(key).get_value());
  }

  U32* hashes = nullptr;
  key_type* keys = nullptr;
  Count allocation_capacity = 0;
  U32 bucket_count = 0;
  U32 active_buckets = 0;
  U32 size = 0;
};

}  // namespace Perimortem::Memory::Container
