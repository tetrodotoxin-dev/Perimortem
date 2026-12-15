// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/toolchain.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/option.hpp"

namespace Perimortem::Memory::Container {
// Resizable lets an algorithm read or change a container's size and write into the resulting range.
// The caller can pass a writable container directly. The Access type preserves the distinction
// between byte storage and typed values, and the container keeps its allocation policy. Keep the
// container alive at the same address while the interface is in use. Resizing can invalidate
// earlier ranges.
template <typename access_type>
class Resizable {
 public:
  // Supply all callbacks for the same container. Resizes report the requested extent on success and
  // preserve the container on failure.
  constexpr Resizable(
      void* context,
      Core::Storage::Option<access_type> (*resize)(void* context, Count size),
      Core::Storage::Option<access_type> (*forgetful_resize)(void* context, Count size),
      Count (*get_size)(const void* context),
      void (*clear)(void* context))
      : context(context),
        resize_callback(resize),
        forgetful_resize_callback(forgetful_resize),
        get_size_callback(get_size),
        clear_callback(clear) {}

  template <typename container_type>
    requires requires(container_type& container, const container_type& readable, Count size) {
      requires __is_convertible(container_type*, void*);
      requires __is_same(Count, decltype(readable.get_size()));
      requires __is_same(void, decltype(container.clear()));
      requires(__is_same(access_type, decltype(container.resize(size))) &&
               __is_same(access_type, decltype(container.forgetful_resize(size)))) ||
                  (__is_same(void, decltype(container.resize(size))) &&
                   __is_same(void, decltype(container.forgetful_resize(size))) &&
                   __is_same(access_type, decltype(container.get_access())));
    }
  Resizable(container_type& container)
      : context(&container),
        resize_callback(resize_container<container_type>),
        forgetful_resize_callback(forgetful_resize_container<container_type>),
        get_size_callback(get_container_size<container_type>),
        clear_callback(clear_container<container_type>) {}

  auto get_size() const -> Count { return get_size_callback(context); }

  // Removes the current values and retains capacity for reuse without allocating.
  auto clear() const -> void { clear_callback(context); }

  // Preserves retained values and initializes new values according to the container's resize rule.
  auto resize(Count size) const -> Core::Storage::Option<access_type> {
    return resize_callback(context, size);
  }

  // The caller writes every returned value before reading it. The container can discard old data.
  auto forgetful_resize(Count size) const -> Core::Storage::Option<access_type> {
    return forgetful_resize_callback(context, size);
  }

 private:
  template <typename container_type>
  static auto get_container_size(const void* context) -> Count {
    return Core::Data::cast<container_type>(context)->get_size();
  }

  template <typename container_type>
  static auto clear_container(void* context) -> void {
    Core::Data::cast<container_type>(context)->clear();
  }

  template <typename container_type>
  static auto resize_container(void* context, Count size) -> Core::Storage::Option<access_type> {
    auto& container = *Core::Data::cast<container_type>(context);
    if constexpr (__is_same(access_type, decltype(container.resize(size)))) {
      return container.resize(size);
    } else {
      container.resize(size);
      return container.get_access();
    }
  }

  template <typename container_type>
  static auto forgetful_resize_container(void* context, Count size)
      -> Core::Storage::Option<access_type> {
    auto& container = *Core::Data::cast<container_type>(context);
    if constexpr (__is_same(access_type, decltype(container.forgetful_resize(size)))) {
      return container.forgetful_resize(size);
    } else {
      container.forgetful_resize(size);
      return container.get_access();
    }
  }

  void* context;
  Core::Storage::Option<access_type> (*resize_callback)(void* context, Count size);
  Core::Storage::Option<access_type> (*forgetful_resize_callback)(void* context, Count size);
  Count (*get_size_callback)(const void* context);
  void (*clear_callback)(void* context);
};

}  // namespace Perimortem::Memory::Container
