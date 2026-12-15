// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/core/view/matrix.hpp"
#include "perimortem/memory/container/resizable.hpp"
#include "perimortem/serialization/formats/rgba8.hpp"

namespace Perimortem::Serialization::Formats {
// Png decodes and encodes row major matrices of four byte Rgba8 samples using storage selected by
// the caller. The codec expands source channels and reverses filters on decode, then selects
// filters and compresses on encode. Sample bytes retain their decoded values, and absent alpha
// becomes opaque. No transfer conversion occurs here.
class Png {
 public:
  // Decodes a PNG byte stream and returns a Matrix View over the supplied output. Use separate
  // storage for the input. A failure after acquiring writable pixels clears the output. Earlier
  // failures and refused storage preserve the destination.
  //
  // CRC 32 validation is skipped in release builds to improve throughput.
  //
  // Benchmarked on AMD Ryzen 9 9950X3D, Arch Linux 6.19.11, using libpng 1.6.58 as a reference (CRC
  // disabled for parity):
  //
  //   Fixture       Perimortem   libpng decode
  //   gradient        134 MB/s         63 MB/s
  //   complex         100 MB/s        100 MB/s
  //   noise           288 MB/s        265 MB/s
  //   icon             51 MB/s         51 MB/s
  //   mandelbrot       43 MB/s        	30 MB/s
  //   zoneplate       143 MB/s        105 MB/s
  //
  static EXPORTED(PERIMORTEM) auto decode(
      Core::View::Bytes source,
      Memory::Container::Resizable<Core::Access::Bytes> output)
      -> Core::Storage::Option<Core::View::Matrix<Rgba8, 2>>;

  // Encodes a two dimensional Rgba8 View to a PNG byte stream. The first row compares None and Sub.
  // Later rows score all five filters and write the residual with the lowest score.
  //
  // Once compression succeeds, replaces the destination with the complete PNG and returns its byte
  // range. Invalid input, compression failure or refused storage leaves the output unchanged.
  //
  // For compression Level::Default is used for all PNGs as it produces the most well rounded
  // results.
  //
  // Benchmarked on AMD Ryzen 9 9950X3D, Arch Linux 6.19.11, using libpng 1.6.58 as a reference
  // using level 6 compression:
  //
  //   Fixture       Perimortem   libpng encode     Compression Ratios
  //   gradient         48 MB/s          7 MB/s       0.99 (smaller)
  //   complex          29 MB/s          5 MB/s       1.05 (bigger)
  //   noise            43 MB/s         22 MB/s       1.02 (bigger)
  //   icon             55 MB/s          9 MB/s       1.01 (bigger)
  //   mandelbrot       16 MB/s          3 MB/s       1.04 (much bigger)
  //   zoneplate        33 MB/s          7 MB/s       1.40 (much bigger)
  //
  static EXPORTED(PERIMORTEM) auto encode(
      Core::View::Matrix<Rgba8, 2> image,
      Memory::Container::Resizable<Core::Access::Bytes> output)
      -> Core::Storage::Option<Core::View::Bytes>;
};

}  // namespace Perimortem::Serialization::Formats
