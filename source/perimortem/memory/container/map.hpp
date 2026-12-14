// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/algorithm/hash.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocation.hpp"
#include "perimortem/memory/container/bucket.hpp"

namespace Perimortem::Memory::Container {
// Map provides unordered lookup of key value pairs. Its allocator supplies storage and controls the
// lifetime of stored keys and values.
//
// Each key must maintain the hash and equality characteristics it had when it was inserted for the
// lifetime of the key value pair. Changing either characteristic through external state is
// undefined behavior because lookup follows the stored control hash.
//
// Every returned value reference continues to designate the same current value until
// `ensure_capacity()`, `clear()`, `reset()`, `insert()`, `assign()`, `remove()`, or
// `find_or_create()` is called. Direct value mutation through a current reference is supported.
//
// `get_capacity()` reports the total number of key value pairs the Map can hold before crossing the
// maximum load. The 90% maximum load belongs to the container capability, so every allocator
// derives the same internal bucket count. Calling `ensure_capacity(get_capacity())` never
// reallocates. The high control bit records occupancy, leaving 31 bits for a power of two bucket
// index. A capacity requiring more than 2^31 buckets terminates instead of wrapping that index. The
// first nonzero capacity request allocates 16 buckets and later growth doubles the bucket count.
//
// The empty representation reserves no storage. Allocators supply aligned allocate and deallocate
// operations together with construct, relocate, destroy and replace for stored values. The
// container owns the table layout.
template <typename key_type, typename value_type, typename allocator_type>
class Map : private allocator_type {
  static constexpr Count allocation_alignment =
      alignof(Container::Bucket<key_type, value_type>) > alignof(U32)
          ? alignof(Container::Bucket<key_type, value_type>)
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

  // Removes every current key value pair while retaining table capacity for reuse. `reset()`
  // returns the Map to its empty representation when retained capacity is no longer useful.
  auto clear() -> void {
    if (!hashes) {
      return;
    }

    for (Count bucket = 0; bucket < bucket_count; bucket++) {
      if (is_occupied(hashes[bucket])) {
        get_allocator().destroy(buckets + bucket, 1);
      }

      hashes[bucket] = 0;
    }

    size = 0;
    active_buckets = 0;
  }

  // Returns the Map to its empty representation. The allocator decides when storage detached by
  // this operation can be reclaimed.
  auto reset() -> void { reset_storage(); }

  // Inserts a missing key by copying the supplied key and value. Lookup completes before either
  // copy, so an existing key leaves both arguments and the Map unchanged and returns None.
  auto insert(const key_type& key, const value_type& value) -> Core::Storage::Option<value_type&>
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
  {
    const auto copy_pair = [&key, &value] { return Bucket(key, value); };

    return insert_if_missing(key, copy_pair);
  }

  // Inserts a missing key by copying the key and moving the supplied value. Lookup completes before
  // the move, so an existing key leaves the value unchanged and returns None.
  auto insert(const key_type& key, value_type&& value) -> Core::Storage::Option<value_type&>
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, value_type &&))
  {
    const auto move_pair = [&key, &value] { return Bucket(key, Core::Data::take(value)); };

    return insert_if_missing(key, move_pair);
  }

  // Copies a replacement value only when the key is already stored. A missing key leaves the Map
  // and supplied value unchanged and returns None.
  auto assign(const key_type& key, const value_type& value) -> Core::Storage::Option<value_type&>
    requires(__is_constructible(value_type, const value_type&))
  {
    const auto selected = [&](value_type& current) -> Core::Storage::Option<value_type&> {
      return replace_value(current, value);
    };

    const auto missing = [] { return Core::Storage::Option<value_type&>(); };

    return find(key).visit(selected, missing);
  }

  // Moves a replacement value only when the key is already stored. A missing key leaves the Map and
  // supplied value unchanged and returns None.
  auto assign(const key_type& key, value_type&& value) -> Core::Storage::Option<value_type&>
    requires(__is_constructible(value_type, value_type &&))
  {
    const auto selected = [&](value_type& current) -> Core::Storage::Option<value_type&> {
      return replace_value_by_move(current, value);
    };

    const auto missing = [] { return Core::Storage::Option<value_type&>(); };

    return find(key).visit(selected, missing);
  }

  // Returns the current value for `key`, or None when the Map does not contain that key. The
  // returned reference follows the Map reference lifetime contract and permits direct value
  // mutation.
  auto find(const key_type& key) -> Core::Storage::Option<value_type&> {
    const auto selected = [this](Count bucket) -> Core::Storage::Option<value_type&> {
      return buckets[bucket].value;
    };

    const auto missing = [] { return Core::Storage::Option<value_type&>(); };

    return find_key(key).visit(selected, missing);
  }

  auto find(const key_type& key) const -> Core::Storage::Option<const value_type&> {
    const auto selected = [this](Count bucket) -> Core::Storage::Option<const value_type&> {
      return buckets[bucket].value;
    };

    const auto missing = [] { return Core::Storage::Option<const value_type&>(); };

    return find_key(key).visit(selected, missing);
  }

  auto contains(const key_type& key) const -> Bool { return bool(find(key)); }

  // Visits every current key value pair in unspecified order. The visitor receives each key as
  // `const key_type&` and each value as `value_type&`, so value mutation cannot invalidate the
  // stored control hash. A structural Map operation ends the supplied references. If the visitor
  // performs one, the remaining traversal may skip or revisit key value buckets in the resulting
  // table.
  template <typename visitor_type>
  auto visit(visitor_type visitor) -> void {
    for (Count bucket = 0; bucket < bucket_count; bucket++) {
      if (is_occupied(hashes[bucket])) {
        const key_type& key = buckets[bucket].key;
        visitor(key, buckets[bucket].value);
      }
    }
  }

  template <typename visitor_type>
  auto visit(visitor_type visitor) const -> void {
    for (Count bucket = 0; bucket < bucket_count; bucket++) {
      if (is_occupied(hashes[bucket])) {
        const key_type& key = buckets[bucket].key;
        const value_type& value = buckets[bucket].value;
        visitor(key, value);
      }
    }
  }

  // Removal marks its bucket as a sentinel so later probes continue to keys displaced by the
  // removed key. A missing key returns False.
  auto remove(const key_type& key) -> Bool {
    const auto erase = [this](Count bucket) {
      get_allocator().destroy(buckets + bucket, 1);
      mark_sentinel(bucket);
      size--;
      return True;
    };

    const auto missing = [] { return False; };

    return find_key(key).visit(erase, missing);
  }

  // Returns the current value for `key`. When the key is missing, copies the key and default
  // constructs its value before any required rehash.
  auto find_or_create(const key_type& key) -> value_type&
    requires(__is_constructible(key_type, const key_type&) && __is_constructible(value_type))
  {
    if (bucket_count == 0) {
      ensure_capacity(1);
    }

    const U32 hash = get_hash(key);
    const auto probe = probe_key(key, hash);
    if (probe.found) {
      return buckets[probe.bucket].value;
    }

    const auto create_pair = [&key] { return Bucket(key, value_type()); };

    construct_bucket(probe.bucket, hash, create_pair);

    const Count bucket = rehash_after_insert(probe.bucket);
    return buckets[bucket].value;
  }

  // Performs lookup without inserting a missing key. None reports that the key is absent.
  auto operator[](const key_type& key) -> Core::Storage::Option<value_type&> { return find(key); }

  auto operator[](const key_type& key) const -> Core::Storage::Option<const value_type&> {
    return find(key);
  }

  constexpr auto get_size() const -> Count { return size; }

  constexpr auto get_capacity() const -> Count { return capacity_for_bucket_count(bucket_count); }

  constexpr auto is_empty() const -> Bool { return size == 0; }

 protected:
  constexpr Map() = default;

  // Explicit construction keeps an allocator argument from silently creating an independent
  // container with its own storage.
  constexpr explicit Map(allocator_type allocator) : allocator_type(Core::Data::take(allocator)) {}

  Map(const Map&) = delete;
  Map(Map&&) = delete;

  auto operator=(const Map&) -> Map& = delete;
  auto operator=(Map&&) -> Map& = delete;
  constexpr ~Map() { reset_storage(); }

  auto copy_from(const Map& rhs) -> void
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
  {
    if (rhs.size == 0) {
      reset_storage();
      return;
    }

    ensure_capacity(rhs.size);
    for (Count bucket = 0; bucket < rhs.bucket_count; bucket++) {
      if (is_occupied(rhs.hashes[bucket])) {
        insert(rhs.buckets[bucket].key, rhs.buckets[bucket].value);
      }
    }
  }

  constexpr auto take(Map&& rhs) -> void {
    hashes = rhs.hashes;
    buckets = rhs.buckets;
    allocation_capacity = rhs.allocation_capacity;
    bucket_count = rhs.bucket_count;
    active_buckets = rhs.active_buckets;
    size = rhs.size;
    rhs.hashes = nullptr;
    rhs.buckets = nullptr;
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
    buckets = nullptr;
    allocation_capacity = 0;
    bucket_count = 0;
    active_buckets = 0;
  }

  static constexpr auto allocation_size(Count capacity) -> Count {
    const Count offset = pair_offset(capacity);
    constexpr Count maximum_size = Count::max;
    if (offset == maximum_size ||
        capacity > (maximum_size - offset) / sizeof(Container::Bucket<key_type, value_type>)) {
      return maximum_size;
    }

    return offset + sizeof(Container::Bucket<key_type, value_type>) * capacity;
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

  // An insertion may rehash after publishing the new pair. Returning that pair's relocated bucket
  // lets `insert` and `find_or_create` return its current value without probing for the key a
  // second time. A same size rehash purges sentinels, while the bucket count grows only when the
  // live pairs require more capacity.
  auto rehash_after_insert(Count inserted_bucket) -> Count {
    if (!requires_rehash()) {
      return inserted_bucket;
    }

    U32 requested_buckets = bucket_count;
    if (Count(size) * 10 > Count(bucket_count) * 9) {
      if (requested_buckets == U32(1) << 31) {
        __builtin_trap();
      }

      requested_buckets <<= 1;
    }

    const auto selected = [](Count bucket) { return bucket; };

    const auto missing = []() -> Count { __builtin_trap(); };

    return grow(requested_buckets, inserted_bucket).visit(selected, missing);
  }

  template <typename factory_type>
  auto construct_bucket(Count bucket, U32 hash, factory_type factory) -> void {
    // Reusing a sentinel does not consume another terminating empty control.
    const Bool activates_bucket = hashes[bucket] == 0;
    get_allocator().construct(buckets + bucket, Core::Data::take(factory));
    hashes[bucket] = mark_occupied(hash);
    size++;
    if (activates_bucket) {
      active_buckets++;
    }
  }

  template <typename factory_type>
  auto insert_if_missing(const key_type& key, factory_type factory)
      -> Core::Storage::Option<value_type&> {
    if (bucket_count == 0) {
      ensure_capacity(1);
    }

    const U32 hash = get_hash(key);
    const auto probe = probe_key(key, hash);
    if (probe.found) {
      return {};
    }

    construct_bucket(probe.bucket, hash, Core::Data::take(factory));

    const Count bucket = rehash_after_insert(probe.bucket);
    return buckets[bucket].value;
  }

  auto replace_value(value_type& destination, const value_type& source) -> value_type& {
    if (&destination == &source) {
      return destination;
    }

    const auto copy_value = [&source] { return value_type(source); };

    return get_allocator().replace(&destination, copy_value);
  }

  auto replace_value_by_move(value_type& destination, value_type& source) -> value_type& {
    if (&destination == &source) {
      return destination;
    }

    const auto move_value = [&source] { return value_type(Core::Data::take(source)); };

    return get_allocator().replace(&destination, move_value);
  }

  auto relocate_bucket(
      Container::Bucket<key_type, value_type>* destination,
      Container::Bucket<key_type, value_type>& source) -> void {
    // Byte copying begins the lifetime of a trivial bucket in raw table storage without adding
    // constructor overhead to scalar rehashing. Nontrivial buckets delegate their lifetime
    // transition to the allocator.
    if constexpr (__is_trivially_copyable(Container::Bucket<key_type, value_type>)) {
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
      if (occupied && stored_hash == control_hash && buckets[bucket].key == key) {
        return Probe(bucket, True);
      }

      if (!occupied && !first_sentinel) {
        first_sentinel = bucket;
      }

      bucket = (bucket + 1) & (bucket_count - 1);
    }
  }

  auto grow(U32 new_bucket_count, Core::Storage::Option<Count> tracked = {})
      -> Core::Storage::Option<Count> {
    // Contiguous control hashes reject most probes before loading a key or value. Sharing their
    // allocation with the aligned buckets keeps table growth and release to one allocator operation
    // each.
    U32* old_hashes = hashes;
    Container::Bucket<key_type, value_type>* old_buckets = buckets;
    const Count old_capacity = allocation_capacity;
    const U32 old_bucket_count = bucket_count;

    auto allocation = get_allocator().template allocate<U8, allocation_alignment>(
        allocation_size(new_bucket_count));
    hashes = Core::Data::cast<U32>(allocation.get_data());
    buckets = Core::Data::cast<Container::Bucket<key_type, value_type>>(
        allocation.get_data() + pair_offset(new_bucket_count));
    allocation_capacity = allocation.get_capacity();
    bucket_count = new_bucket_count;
    active_buckets = 0;
    size = 0;
    for (Count bucket = 0; bucket < bucket_count; bucket++) {
      hashes[bucket] = 0;
    }

    Core::Storage::Option<Count> relocated_bucket;

    for (Count bucket = 0; bucket < old_bucket_count; bucket++) {
      if (!is_occupied(old_hashes[bucket])) {
        continue;
      }

      const Count destination = probe_key(old_buckets[bucket].key, old_hashes[bucket]).bucket;
      relocate_bucket(buckets + destination, old_buckets[bucket]);
      hashes[destination] = old_hashes[bucket];
      active_buckets++;
      size++;
      get_allocator().destroy(old_buckets + bucket, 1);

      const auto untracked = [] { return False; };

      const auto is_tracked = [bucket](Count index) { return Bool(bucket == index); };

      if (tracked.visit(is_tracked, untracked)) {
        relocated_bucket = destination;
      }
    }

    get_allocator().template deallocate<allocation_alignment>(
        Allocation<U8>(Core::Data::cast<U8>(old_hashes), old_capacity));
    return relocated_bucket;
  }

  static constexpr auto pair_offset(Count capacity) -> Count {
    if (capacity > Count::max / sizeof(U32)) {
      return Count::max;
    }

    const Count controls = sizeof(U32) * capacity;
    if (controls > Count::max - (alignof(Container::Bucket<key_type, value_type>) - 1)) {
      return Count::max;
    }

    return Core::Data::align<alignof(Container::Bucket<key_type, value_type>)>(controls);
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
  Container::Bucket<key_type, value_type>* buckets = nullptr;
  Count allocation_capacity = 0;
  U32 bucket_count = 0;
  U32 active_buckets = 0;
  U32 size = 0;
};

}  // namespace Perimortem::Memory::Container
