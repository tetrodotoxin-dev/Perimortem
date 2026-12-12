// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/toolchain.hpp"

#include "perimortem/core/data.hpp"

namespace Perimortem::Memory::Container {
// Resizable lets an algorithm change a container's size and write into the resulting range. The
// Access type preserves the distinction between byte storage and typed values. The container keeps
// its allocation policy. Keep the container alive at the same address while the interface is in
// use. Resizing can invalidate earlier ranges into the container.
template <typename access_type>
class Resizable {
 public:
  // Adapts storage supplied through function pointers. Both callbacks use the same context and
  // return the resized range. A failed request leaves the container unchanged and returns empty
  // access. The context is available through every resize call.
  constexpr Resizable(
      void* context,
      access_type (*resize)(void* context, Count size),
      access_type (*forgetful_resize)(void* context, Count size))
      : context(context), resize_callback(resize), forgetful_resize_callback(forgetful_resize) {}

  template <typename container_type>
    requires requires(container_type& container, Count size) {
      container.resize(size);
      container.forgetful_resize(size);
      requires __is_same(access_type, decltype(container.get_access()));
    }

  // Explicit construction prevents an implicit conversion from granting access to resize a
  // container. The container must support both operations and supply the selected Access type.
  explicit Resizable(container_type& container)
      : context(&container),
        resize_callback(resize_container<container_type>),
        forgetful_resize_callback(forgetful_resize_container<container_type>) {}

  // Preserves retained values and initializes new values according to the container's resize rule.
  auto resize(Count size) const -> access_type { return resize_callback(context, size); }

  // The caller writes every returned value before reading it. The container can discard old data.
  auto forgetful_resize(Count size) const -> access_type {
    return forgetful_resize_callback(context, size);
  }

 private:
  template <typename container_type>
  static auto resize_container(void* context, Count size) -> access_type {
    auto& container = *Core::Data::cast<container_type>(context);
    container.resize(size);
    return container.get_access();
  }

  template <typename container_type>
  static auto forgetful_resize_container(void* context, Count size) -> access_type {
    auto& container = *Core::Data::cast<container_type>(context);
    container.forgetful_resize(size);
    return container.get_access();
  }

  void* context;
  access_type (*resize_callback)(void* context, Count size);
  access_type (*forgetful_resize_callback)(void* context, Count size);
};

}  // namespace Perimortem::Memory::Container
