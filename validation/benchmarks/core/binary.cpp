// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/reader/binary.hpp"

#include "toolchain/toolchain.hpp"
#include "toolchain/validation/benchmark.hpp"

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/binary.hpp"
#include "perimortem/system/random.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;
using namespace Toolchain::Validation;

static Storage::Bytes<1 << 12> io_buffer;

auto fill_buffer() -> void {
  Count* data = Data::cast<Count>(io_buffer.get_access().get_data());
  for (Count i = 0; i < io_buffer.get_size() / 8; i++) {
    data[i] = Random::generate();
  }
}

static Harness BinaryBench = {
  .name = "Binary I/O",
  .setup = fill_buffer,
};

VALIDATION_BENCHMARK(BinaryBench, binary_read_32) {
  Reader::Binary<Data::ByteOrder::Little> reader(io_buffer.get_view());
  U32 accumulator = 0;
  while (reader.get_location() < io_buffer.get_size() - 64) {
    auto value_visitor = [&](U32 value) { accumulator ^= value; };

    auto none_visitor = [] {};

    reader.read_u32().visit(value_visitor, none_visitor);
  }

  Benchmark::prevent_optimization(accumulator);
}

VALIDATION_BENCHMARK(BinaryBench, binary_read_64) {
  Reader::Binary<Data::ByteOrder::Little> reader(io_buffer.get_view());
  U64 accumulator = 0;
  while (reader.get_location() < io_buffer.get_size() - 64) {
    auto value_visitor = [&](U64 value) { accumulator ^= value; };

    auto none_visitor = [] {};

    reader.read_u64().visit(value_visitor, none_visitor);
  }

  Benchmark::prevent_optimization(accumulator);
}

VALIDATION_BENCHMARK(BinaryBench, binary_read_view) {
  Reader::Binary<Data::ByteOrder::Little> reader(io_buffer.get_view());
  Count accumulator = 0;
  while (reader.get_location() < io_buffer.get_size() - 64) {
    auto value_visitor = [&](View::Bytes chunk) { accumulator ^= chunk.get_size(); };

    auto none_visitor = [] {};

    reader.read_bytes(16).visit(value_visitor, none_visitor);
  }

  Benchmark::prevent_optimization(accumulator);
}

VALIDATION_BENCHMARK(BinaryBench, binary_write_32) {
  Writer::Binary<Data::ByteOrder::Little> writer(io_buffer.get_access());
  while (writer.get_location() < io_buffer.get_size() - 64) {
    writer << U32(writer.get_location());
  }

  Count writer_location = writer.get_location();
  Benchmark::prevent_optimization(writer_location);
}

VALIDATION_BENCHMARK(BinaryBench, binary_write_64) {
  Writer::Binary<Data::ByteOrder::Little> writer(io_buffer.get_access());
  while (writer.get_location() < io_buffer.get_size() - 64) {
    writer << U64(writer.get_location());
  }

  Count writer_location = writer.get_location();
  Benchmark::prevent_optimization(writer_location);
}

VALIDATION_BENCHMARK(BinaryBench, binary_write_view) {
  Writer::Binary<Data::ByteOrder::Little> writer(io_buffer.get_access());
  while (writer.get_location() < io_buffer.get_size() - 64) {
    writer << "16 characters!!!"_view;
  }

  Count writer_location = writer.get_location();
  Benchmark::prevent_optimization(writer_location);
}
