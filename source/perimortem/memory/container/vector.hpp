// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/toolchain.hpp"

#include "perimortem/core/access/vector.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/vector.hpp"
#include "perimortem/memory/allocation.hpp"

namespace Perimortem::Memory::Container {

// Vector stores contiguous mutable values with independent size and capacity.
// The allocator supplies storage and value lifetimes while the container
// shares the sequence operations across allocation systems.
//
// Default construction reserves no storage. Views and writable Access describe
// the current values without allocating or changing size. An unreserved Vector
// supplies empty Access with a null pointer. Retained capacity can supply an
// empty Access with its existing storage address.
//
// `clear()` removes current values while retaining capacity. `reset()` detaches
// the allocation. The selected lifetime rule determines when removed values
// are destroyed and detached storage is reclaimed.
//
// Copies receive independent current storage. Moves transfer the allocation
// and leave the source empty and reusable under its original allocator. A
// returned reference remains current until an operation replaces its value,
// relocates it or replaces the allocation. Direct value mutation is supported.
//
// Allocators supply typed Allocation, allocate, construct, relocate, destroy,
// replace, deallocate and next_capacity operations. The container uses only
// those public operations, allowing independent allocators to reuse it.
template <typename type, typename allocator_type>
class Vector : private allocator_type {

 public:
  constexpr operator Core::View::Vector<type>() const { return get_view(); }

  // Appends a copy of `value` and returns its stored value. `value` may refer
  // to a current value because growth constructs the copy before relocating
  // storage.
  constexpr auto insert(const type& value) -> type& {
    const auto copy_value = [&value] { return type(value); };
    return insert_value(copy_value);
  }

  // Appends by moving `value` and returns its stored value. `value` may refer
  // to a current value because growth transfers it before relocating storage.
  // That current value remains alive in its moved from state until relocation.
  constexpr auto insert(type&& value) -> type& {
    const auto move_value = [&value] { return type(Core::Data::take(value)); };
    return insert_value(move_value);
  }

  // Appends copies of `view`. The source may refer to the current Vector
  // because growth constructs the appended values before relocating the
  // current allocation.
  constexpr auto concat(Core::View::Vector<type> view) -> void
    requires(__is_constructible(type, const type&))
  {
    if (view.is_empty()) {
      return;
    }

    const Count previous_size = size;
    const Count required_size = size + view.get_size();
    if (required_size <= block.get_capacity()) {
      for (Count index = 0; index < view.get_size(); index++) {
        const auto copy_value = [&view, index] {
          return type(view.get_data()[index]);
        };

        get_allocator().construct(
            block.get_data() + previous_size + index, copy_value);
      }
    } else {
      const Count requested_capacity =
          get_allocator().next_capacity(block.get_capacity(), required_size);
      auto allocation =
          get_allocator().template allocate<type>(requested_capacity);
      for (Count index = 0; index < view.get_size(); index++) {
        const auto copy_value = [&view, index] {
          return type(view.get_data()[index]);
        };

        get_allocator().construct(
            allocation.get_data() + previous_size + index, copy_value);
      }

      replace_allocation(Core::Data::take(allocation));
    }

    size = required_size;
  }

  // Removes the selected value in O(1) value operations by sacrificing relative
  // order. The last value replaces it before the size decreases by one.
  // Every other current value keeps its address and identity. References to the
  // selected value or former last value no longer identify the same current
  // value. An index outside the current size leaves the Vector unchanged and
  // returns False.
  constexpr auto remove(Count index) -> Bool {
    if (index >= size) {
      return False;
    }

    const Count last_index = size - 1;
    if constexpr (__is_trivially_copyable(type)) {
      if (index != last_index) {
        if consteval {
          get_allocator().replace(
              block.get_data() + index, block.get_data()[last_index]);
        } else {
          Core::Data::copy(
              Core::Data::cast<U8>(block.get_data() + index),
              block.get_data() + last_index);
        }
      }
    } else {
      if (index != last_index) {
        get_allocator().replace(
            block.get_data() + index, block.get_data()[last_index]);
      }
    }

    get_allocator().destroy(block.get_data() + last_index, 1);
    size--;
    return True;
  }

  // Removes the selected value in O(n) value operations to preserve relative
  // order. Each later value moves one position toward the front before the size
  // decreases by one. Values before the selected index keep their
  // address and identity. References at or after that index no longer identify
  // the same current value. An index outside the current size leaves the Vector
  // unchanged and returns False.
  constexpr auto remove_stable(Count index) -> Bool {
    if (index >= size) {
      return False;
    }

    const Count last_index = size - 1;
    if constexpr (__is_trivially_copyable(type)) {
      if (index != last_index) {
        if consteval {
          for (Count shift = index; shift < last_index; shift++) {
            get_allocator().replace(
                block.get_data() + shift, block.get_data()[shift + 1]);
          }
        } else {
          Core::Data::move(
              Core::Data::cast<U8>(block.get_data() + index),
              block.get_data() + index + 1, last_index - index);
        }
      }
    } else {
      for (Count shift = index; shift < last_index; shift++) {
        get_allocator().replace(
            block.get_data() + shift, block.get_data()[shift + 1]);
      }
    }

    get_allocator().destroy(block.get_data() + last_index, 1);
    size--;
    return True;
  }

  // Changes size while preserving values that remain within the new range.
  // Growth within the current capacity does not replace the allocation. Every
  // added value is value initialized. Shrinking, including to zero, retains the
  // allocation while the allocator retires each removed value.
  //
  // The value type must support default construction because this operation can
  // grow. `retain()` supports shrinking types without a default constructor.
  constexpr auto resize(Count new_size) -> void
    requires(__is_constructible(type))
  {
    if (new_size == size) {
      return;
    }

    if (new_size < size) {
      retain(0, new_size);
      return;
    }

    ensure_capacity(new_size);
    for (Count index = size; index < new_size; index++) {
      const auto create_value = [] { return type(); };
      get_allocator().construct(block.get_data() + index, create_value);
    }

    size = new_size;
  }

  // Changes size without preserving current values. The allocation is reused
  // only when `new_size` is greater than half capacity and does not exceed
  // capacity. Every other nonzero size resets the Vector before asking its
  // allocator for replacement capacity, avoiding a copy and allowing the
  // allocator to select storage for the new size.
  //
  // A requested size of zero sets the Vector to its empty representation. The
  // operation is limited to trivial value lifetimes so allocators can discard
  // or expose storage without an observable lifetime transition. Added values
  // have unspecified state and must be completely overwritten before they are
  // read.
  constexpr auto forgetful_resize(Count new_size) -> void
    requires(
        __is_trivially_constructible(type) && __is_trivially_destructible(type))
  {
    const Count current_capacity = block.get_capacity();
    if (new_size <= current_capacity && new_size > (current_capacity >> 1)) {
      size = new_size;
      return;
    }

    reset();
    ensure_capacity(new_size);
    size = new_size;
  }

  // Destructively slices the stored values without supporting extension.
  // `start` removes values from the front and `count` is clipped to the
  // remaining range. A start outside the current size or a count of zero clears
  // the Vector while retaining its allocation.
  //
  // A nonzero start moves retained values at O(n) cost. No allocation occurs
  // and capacity remains unchanged. The allocator retires every omitted value.
  constexpr auto retain(Count start, Count count) -> void {
    if (start >= size || count == 0) {
      clear();
      return;
    }

    const Count available = size - start;
    const Count retained = count < available ? count : available;
    if (start != 0) {
      if constexpr (__is_trivially_copyable(type)) {
        if consteval {
          for (Count index = 0; index < retained; index++) {
            get_allocator().replace(
                block.get_data() + index, block.get_data()[start + index]);
          }
        } else {
          Core::Data::move(
              Core::Data::cast<U8>(block.get_data()), block.get_data() + start,
              retained);
        }
      } else {
        for (Count index = 0; index < retained; index++) {
          get_allocator().replace(
              block.get_data() + index, block.get_data()[start + index]);
        }
      }
    }

    retire_range(retained, size);
    size = retained;
  }

  // Removes every current value while retaining capacity for reuse.
  constexpr auto clear() -> void {
    retire_range(0, size);
    size = 0;
  }

  // Returns the Vector to its allocation free empty representation. The
  // allocator handles every current value lifetime and decides when detached
  // storage can be reclaimed.
  constexpr auto reset() -> void {
    if (block.get_data()) {
      get_allocator().deallocate(block, size);
    }

    block = {};
    size = 0;
  }

  // Reserves capacity for at least `required_size` values without changing size
  // or values. Existing references remain current when the request fits the
  // present allocation. Growth relocates every current value.
  constexpr auto ensure_capacity(Count required_size) -> void {
    if (required_size <= block.get_capacity()) {
      return;
    }

    const Count requested_capacity =
        get_allocator().next_capacity(block.get_capacity(), required_size);
    auto allocation =
        get_allocator().template allocate<type>(requested_capacity);
    replace_allocation(Core::Data::take(allocation));
  }

  // Returns the value at `index`, or None when the index is outside the current
  // size. The returned reference remains current until an operation replaces
  // the allocation or relocates or replaces the value at that address.
  constexpr auto operator[](Count index) const
      -> Core::Storage::Option<const type&> {
    if (index >= size) {
      return {};
    }

    return block.get_data()[index];
  }

  constexpr auto operator[](Count index) -> Core::Storage::Option<type&> {
    if (index >= size) {
      return {};
    }

    return block.get_data()[index];
  }

  constexpr auto get_size() const -> Count { return size; }
  constexpr auto get_capacity() const -> Count { return block.get_capacity(); }
  constexpr auto get_view() const -> Core::View::Vector<type> {
    if (is_empty()) {
      return Core::View::Vector<type>();
    }

    return Core::View::Vector<type>(block.get_data()[0], size);
  }

  // Observes writable values without allocating or changing capacity. Zero
  // capacity supplies empty Access. Retained storage also supplies empty Access
  // after clear() without constructing a value.
  constexpr auto get_access() -> Core::Access::Vector<type> {
    return Core::Access::Vector<type>(block.get_data(), size);
  }

  constexpr auto is_empty() const -> Bool { return size == 0; }

 protected:
  constexpr Vector() = default;
  // Explicit construction keeps an allocator argument from silently creating
  // an independent container with its own storage.
  constexpr explicit Vector(allocator_type allocator)
      : allocator_type(Core::Data::take(allocator)) {}
  Vector(const Vector&) = delete;
  Vector(Vector&&) = delete;
  auto operator=(const Vector&) -> Vector& = delete;
  auto operator=(Vector&&) -> Vector& = delete;

  constexpr ~Vector() {
    if (block.get_data()) {
      get_allocator().deallocate(block, size);
    }
  }

  constexpr auto copy_from(const Vector& rhs) -> void {
    copy_from(rhs.get_view());
  }

  constexpr auto copy_from(Core::View::Vector<type> rhs) -> void {
    if (rhs.get_size() == 0) {
      reset();
      return;
    }

    ensure_capacity(rhs.get_size());
    for (Count index = 0; index < rhs.get_size(); index++) {
      const auto copy_value = [&rhs, index] {
        return type(rhs.get_data()[index]);
      };

      get_allocator().construct(block.get_data() + index, copy_value);
    }

    size = rhs.get_size();
  }

  constexpr auto take(Vector&& rhs) -> void {
    block = Core::Data::take(rhs.block);
    size = rhs.size;
    rhs.block = {};
    rhs.size = 0;
  }

  constexpr auto get_allocator() -> allocator_type& { return *this; }
  constexpr auto get_allocator() const -> const allocator_type& {
    return *this;
  }

 private:
  constexpr auto retire_range(Count begin, Count end) -> void {
    if (begin == end) {
      return;
    }

    get_allocator().destroy(block.get_data() + begin, end - begin);
  }

  template <typename factory_type>
  constexpr auto insert_value(factory_type factory) -> type& {
    const Count index = size;
    const Count required_size = size + 1;
    if (required_size <= block.get_capacity()) {
      get_allocator().construct(
          block.get_data() + index, Core::Data::take(factory));
    } else {
      const Count requested_capacity =
          get_allocator().next_capacity(block.get_capacity(), required_size);
      auto allocation =
          get_allocator().template allocate<type>(requested_capacity);

      // The source used by `factory` may be a current value. Construct the
      // insertion before relocation can move from or retire that source.
      get_allocator().construct(
          allocation.get_data() + index, Core::Data::take(factory));
      replace_allocation(Core::Data::take(allocation));
    }

    size++;
    return block.get_data()[index];
  }

  constexpr auto relocate_values(type* destination, type* source, Count count)
      -> void {
    if (source == nullptr) {
      return;
    }

    // Byte copying preserves trivial values across both raw and constructed
    // storage. Nontrivial values delegate lifetime creation to their allocator.
    if constexpr (__is_trivially_copyable(type)) {
      if consteval {
        for (Count index = 0; index < count; index++) {
          get_allocator().relocate(destination + index, source[index]);
        }
      } else {
        Core::Data::copy(Core::Data::cast<U8>(destination), source, count);
      }
    } else {
      for (Count index = 0; index < count; index++) {
        get_allocator().relocate(destination + index, source[index]);
      }
    }
  }

  template <typename allocation_type>
  constexpr auto replace_allocation(allocation_type&& allocation) -> void {
    // Relocation completes before the allocator can reclaim the former
    // allocation. Publish the replacement only after every current value has
    // reached it.
    relocate_values(allocation.get_data(), block.get_data(), size);
    if (block.get_data()) {
      get_allocator().deallocate(block, size);
    }

    block = Core::Data::take(allocation);
  }

  typename allocator_type::template Allocation<type> block;
  Count size = 0;
};

}  // namespace Perimortem::Memory::Container
