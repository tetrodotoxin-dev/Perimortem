// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/memory/allocator/alignment.hpp"
#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "perimortem/memory/allocator/values.hpp"

namespace Perimortem::Memory::Allocator {

// Thread constructs values in Bibliotheca blocks and remits them after use.
// Every operation on a block stays on the thread that allocated it.
class Thread : public Values {
 public:
  template <typename type, Count alignment = alignof(type)>
  static auto allocate(Count count) -> Allocation<type> {
    auto storage = Bibliotheca::check_out(
        Alignment<alignment, Bibliotheca::allocation_alignment>::
            template get_allocation_size<type>(count));
    return Alignment<alignment, Bibliotheca::allocation_alignment>::
        template apply<type>(storage);
  }

  // Destroys count current values and remits the complete allocation. The block
  // must come from this thread's allocator and loses access after return.
  // A custom alignment must match the allocation request so remittance can
  // recover the original address stored before the aligned values.
  template <Count alignment = 0, typename type>
  static auto deallocate(Allocation<type> block, Count count = 0) -> void {
    if (!block.get_data()) {
      return;
    }

    constexpr Count required = alignment == 0 ? alignof(type) : alignment;
    Values::destroy(block.get_data(), count);
    Bibliotheca::remit(
        Alignment<required, Bibliotheca::allocation_alignment>::get_original(
            Core::Data::cast<U8>(block.get_data())));
  }

  // Bibliotheca already rounds requests into size classes. Requesting only
  // the missing capacity avoids applying a second geometric growth rule.
  static constexpr auto next_capacity(Count, Count required, Count = 0)
      -> Count {
    return required;
  }
};

}  // namespace Perimortem::Memory::Allocator
