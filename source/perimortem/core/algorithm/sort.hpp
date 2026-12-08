// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/vector.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/storage/vector.hpp"

namespace Perimortem::Core::Algorithm {

// Sort orders mutable contiguous values in place without allocating and returns
// access to that same range. Ordering requires `operator>`, move construction
// and move assignment. Values exchange through a temporary, which leaves a
// value unchanged when it is selected twice. The const array overload returns
// a sorted Storage::Vector because const storage cannot be reordered in place.
//
// Introsort combines quick partitions with a heap fallback to preserve a worst
// case O(n log n) bound, then completes deferred small partitions with one
// insertion pass. Ordering is not stable, and every pointer or reference into
// the range can identify a different value after sorting.
class Sort {
 public:
  template <typename type>
  constexpr auto operator()(Core::Access::Vector<type> access) const
      -> Core::Access::Vector<type> {
    if (access.get_size() <= 1) {
      return access;
    }

    // Lambdas keep the specialized helpers inside one sort instantiation. Do
    // not mark them `constexpr`. Clang generated code that measured up to forty
    // percent slower for large arrays when the lambdas carried that specifier.
    auto data = access.get_data();
    auto size = access.get_size();

    auto exchange = [](type& left, type& right) -> void {
      if (&left == &right) {
        return;
      }

      type temporary(Core::Data::take(left));
      left = Core::Data::take(right);
      right = Core::Data::take(temporary);
    };

    // Median selection from three indexes reduces the chance of a poor pivot.
    // Passing three indexes individually produced better generated code than a
    // temporary array in local tests.
    //
    // Best performing out of a few tested options:
    // https://godbolt.org/z/ddovqjosc
    auto branchless_median_three = [](const type* data, Count a, Count b,
                                      Count c) -> Count {
      Bool a_bigger_b = data[a] > data[b];
      Bool a_bigger_c = data[a] > data[c];
      Bool b_bigger_c = data[b] > data[c];
      Count index[] = {a, b, c};
      return index
          [(a_bigger_b == a_bigger_c).value + (a_bigger_c ^ b_bigger_c).value];
    };

    // A ninther samples the complete span so clustered values do not dominate
    // one local median.
    auto ninther_median = [&](type* data, Count size) -> Count {
      auto group = size / 8;
      auto a = branchless_median_three(data, 0, group, group * 2);
      auto b = branchless_median_three(data, group * 3, group * 4, group * 5);
      auto c = branchless_median_three(data, group * 6, group * 7, size - 1);
      return branchless_median_three(data, a, b, c);
    };

    auto heapify_max =
        [&exchange](type* partition, Count size, Count root_index) -> void {
      auto left = 2 * root_index + 1;
      while (left < size) {
        auto largest = left;

        if (left + 1 < size && partition[left + 1] > partition[left]) {
          largest += 1;
        }

        if (!(partition[largest] > partition[root_index])) {
          return;
        }

        exchange(partition[root_index], partition[largest]);
        root_index = largest;
        left = 2 * root_index + 1;
      }
    };

    // Introsort switches a partition to heapsort when its depth budget is
    // exhausted. Heapsort is used since it guarantees O(n log n) work even
    // after pathological pivot choices and only requires stack memory.
    auto heap_sort = [&heapify_max, &exchange](
                         type* partition, Count size) -> void {
      for (Count i = size / 2; i > 0; i--) {
        heapify_max(partition, size, i - 1);
      }

      for (Count i = size - 1; i > 0; i--) {
        exchange(partition[0], partition[i]);
        heapify_max(partition, i, 0);
      }
    };

    // Introsort stops partitioning ranges at `insertion_sort_cutoff` to avoid
    // more partition and recursive call overhead. A single insertion pass over
    // the complete, nearly ordered array finishes every deferred range.
    auto insertion_sort = [&exchange](type* data, Count size) -> void {
      for (Count i = 1; i < size; i++) {
        if (!(data[i - 1] > data[i])) {
          continue;
        }

        // The first comparison proves `j - 1` valid. Testing `j` after each
        // swap keeps the index unsigned without allowing it to wrap below zero.
        Count j = i;
        do {
          exchange(data[j - 1], data[j]);
          j--;
        } while (j > 0 && data[j - 1] > data[j]);
      }
    };

    auto quick_partition = [&exchange](
                               type* partition, Count partition_size,
                               Count pivot_index) -> Count {
      exchange(partition[pivot_index], partition[partition_size - 1]);

      Count new_pivot = 0;
      for (Count i = 0; i < partition_size - 1; i++) {
        if (!(partition[i] > partition[partition_size - 1])) {
          exchange(partition[new_pivot], partition[i]);
          new_pivot++;
        }
      }

      exchange(partition[new_pivot], partition[partition_size - 1]);
      return new_pivot;
    };

    // At 32 or fewer values, the final insertion pass completes the nearly
    // ordered range with less work than another partition.
    constexpr auto insertion_sort_cutoff = Count(32);

    // Partitions larger than 128 use nine samples spread across their complete
    // range. Below that threshold the extra six comparisons cost more than the
    // additional pivot stability measured in local benchmarks.
    constexpr auto ninther_median_cutoff = Count(128);

    auto introsort = [&](this auto&& self, type* partition,
                         Count partition_size, Count depth) -> void {
      while (partition_size > insertion_sort_cutoff) {
        depth -= 1;
        if (depth == 0) {
          heap_sort(partition, partition_size);
          return;
        }

        Count pivot_index = (partition_size > ninther_median_cutoff)
                                ? ninther_median(partition, partition_size)
                                : branchless_median_three(
                                      partition, Count(0), partition_size / 2,
                                      partition_size - 1);

        Count split = quick_partition(partition, partition_size, pivot_index);
        if (split < partition_size - split - 1) {
          self(partition, split, depth);
          partition += split + 1;
          partition_size -= split + 1;
        } else {
          self(partition + split + 1, partition_size - split - 1, depth);
          partition_size = split;
        }
      }
    };

    // Twice the bit width bounds the number of nested quicksort partitions.
    // Exhausting that budget switches the remaining partition to heap sort,
    // preserving the worst case O(n log n) bound.
    introsort(data, size, 2 * Core::Math::Scalar::bit_width(size));

    insertion_sort(data, size);
    return access;
  }

  template <typename type, Count item_count>
  consteval auto operator()(const type (&data)[item_count]) const
      -> Core::Storage::Vector<type, item_count> {
    Core::Storage::Vector<type, item_count> output;
    for (Count i = 0; i < item_count; i++) {
      output[i] = data[i];
    }

    operator()(output.get_access());
    return output;
  }

  template <typename type, Count item_count>
  constexpr auto operator()(type (&data)[item_count]) const
      -> Core::Access::Vector<type> {
    return operator()(Core::Access::Vector<type>(data));
  }
};

inline constexpr Sort sort;

}  // namespace Perimortem::Core::Algorithm
