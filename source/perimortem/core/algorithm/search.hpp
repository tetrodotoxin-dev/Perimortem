// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/vector.hpp"

namespace Perimortem::Core::Algorithm {
// Contains functions for evaluating positional queries over contiguous storage.
class Search {
 public:
  // Optimized search for quickly finding a byte sequence inside of an arbitrary byte blob. Returns
  // the first valid offset that contains the value if one exists.
  static EXPORTED(PERIMORTEM) auto match(View::Bytes source, View::Bytes value)
      -> Storage::Option<Count>;

  // Optimized search for quickly finding an exact byte value inside of an arbitrary byte blob.
  // Returns the first valid offset that contains the value if one exists.
  static EXPORTED(PERIMORTEM) auto match(View::Bytes source, U8 value) -> Storage::Option<Count>;

  // Searches a Vector for an exact value using the standard comparision operator.
  template <typename value_type>
  static constexpr auto match(View::Vector<value_type> source, const value_type& value)
      -> Storage::Option<Count> {
    const auto* data = source.get_data();
    for (Count index = 0; index < source.get_size(); index++) {
      if (data[index] == value) {
        return index;
      }
    }

    return {};
  }

  // Flexible search that uses a provided comparision to evaluate each candidate. Evaluation is only
  // run once for each element until the first valid candidate is found.
  template <typename value_type, typename evaluation_func>
    requires requires(evaluation_func candidate, const value_type& value) {
      Bool(candidate(value));
    }
  static constexpr auto candidate(View::Vector<value_type> source, evaluation_func evaluation)
      -> Storage::Option<Count> {
    const auto* data = source.get_data();
    for (Count index = 0; index < source.get_size(); index++) {
      if (evaluation(data[index])) {
        return index;
      }
    }

    return {};
  }

  // Performs a stable search for the minimum element in a container returning it's index. Returns
  // the earliest element in the vector in the event of a tie. Empty Views always return 0.
  template <typename element_type>
  static constexpr auto min(View::Vector<element_type> source) -> Count {
    const auto* data = source.get_data();
    Count target_index = 0;
    for (Count index = 1; index < source.get_size(); index++) {
      if (data[index] < data[target_index]) {
        target_index = index;
      }
    }

    return target_index;
  }

  // Performs a stable search for the maximum element in a container returning it's index. Returns
  // the earliest element in the vector in the event of a tie. Empty Views always return 0.
  template <typename element_type>
  static constexpr auto max(View::Vector<element_type> source) -> Count {
    const auto* data = source.get_data();
    Count target_index = 0;
    for (Count index = 1; index < source.get_size(); index++) {
      if (data[index] > data[target_index]) {
        target_index = index;
      }
    }

    return target_index;
  }
};

}  // namespace Perimortem::Core::Algorithm
