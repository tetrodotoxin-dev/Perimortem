// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/abi/formats/png.h"

#include "perimortem/memory/allocator/limits.hpp"
#include "perimortem/memory/thread/vector.hpp"
#include "perimortem/serialization/formats/png.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

static auto to_access(perimortem_option_access_bytes value) -> Storage::Option<Access::Bytes> {
  if (!value.data || value.size > Count::max) {
    return {};
  }

  return Access::Bytes(value.data[0], value.size);
}

static auto resize(void* context, Count size) -> Storage::Option<Access::Bytes> {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  return to_access(output.resize(output.context, size));
}

static auto forgetful_resize(void* context, Count size) -> Storage::Option<Access::Bytes> {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  return to_access(output.forgetful_resize(output.context, size));
}

static auto get_size(const void* context) -> Count {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  return output.get_size(output.context);
}

static auto clear(void* context) -> void {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  output.clear(output.context);
}

static auto valid_output(perimortem_resizable_bytes output) -> Bool {
  return output.resize && output.forgetful_resize && output.get_size && output.clear;
}

auto perimortem_png_decode(perimortem_view_bytes source, perimortem_resizable_bytes output)
    -> perimortem_matrix_size_2d {
  const Bool valid = valid_output(output);
  if (!valid || !source.data || source.size == 0 || source.size > Count::max) {
    return {};
  }

  const Container::Resizable<Access::Bytes> buffer(
      &output, resize, forgetful_resize, get_size, clear);
  const auto decoded = [](View::Matrix<Formats::Rgba8, 2> image) {
    return perimortem_matrix_size_2d{{image.get_extent(0), image.get_extent(1)}};
  };

  const auto failed = [] { return perimortem_matrix_size_2d(); };

  return Formats::Png::decode(View::Bytes(source.data[0], source.size), buffer)
      .visit(decoded, failed);
}

auto perimortem_png_encode(
    perimortem_matrix_size_2d dimensions,
    perimortem_view_bytes pixels,
    perimortem_resizable_bytes output) -> perimortem_option_view_bytes {
  const Bool valid = valid_output(output);
  if (!valid || !pixels.data || pixels.size == 0 || pixels.size > Count::max) {
    return {};
  }

  constexpr Count pixel_size = sizeof(Formats::Rgba8);
  const U64 count = U64(dimensions.axes[0]) * dimensions.axes[1];
  if (pixels.size > Allocator::largest_block_size || pixels.size % pixel_size != 0 ||
      count != pixels.size / pixel_size) {
    return {};
  }

  // The ABI receives byte storage. Copy the samples into live Rgba8 values before making a typed
  // Matrix View.
  Thread::Vector<Formats::Rgba8> samples;
  samples.resize(count);
  Data::copy(Data::cast<U8>(samples.get_access().get_data()), pixels.data, pixels.size);

  const Math::Size<U32, 2> shape({{dimensions.axes[0], dimensions.axes[1]}});
  const View::Matrix<Formats::Rgba8, 2> image(shape, samples.get_view());
  const Container::Resizable<Access::Bytes> buffer(
      &output, resize, forgetful_resize, get_size, clear);
  const auto encoded = [](View::Bytes bytes) {
    return perimortem_option_view_bytes(bytes.get_data(), bytes.get_size());
  };

  const auto failed = [] { return perimortem_option_view_bytes(); };

  return Formats::Png::encode(image, buffer).visit(encoded, failed);
}
