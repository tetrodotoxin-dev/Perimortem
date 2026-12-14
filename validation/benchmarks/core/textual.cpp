// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/reader/textual.hpp"

#include "toolchain/toolchain.hpp"
#include "toolchain/validation/benchmark.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/core/writer/textual.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;

static constexpr Count text_batch = 1024;

static Harness TextualBench = {
  .name = "Processing Text",
};

VALIDATION_BENCHMARK(TextualBench, write_flags_x1024) {
  Storage::Vector<Bool, 16> values = {
    {True, False, True, False, False, True, False, True, True, True, True, False, True, False,
     False, False}};

  Storage::Bytes<20> buffer;
  for (Count i = 0; i < text_batch; i++) {
    const auto index = i & 0xF;
    Writer::Textual writer(buffer.get_access().slice(index, 20));
    writer << values[index];
  }

  Benchmark::prevent_optimization(buffer[0]);
}

VALIDATION_BENCHMARK(TextualBench, write_ints_x1024) {
  Storage::Vector<S32, 16> values = {
    {10, 1401, -120, 987109, 3, -10, 242, 5131, -2147483648, 2147483647, -987654321, 123456789, 0,
     -1, 9999999, -100}};

  Count accumulator = 0;
  for (Count i = 0; i < text_batch; i++) {
    Storage::Bytes<8> buffer;
    Writer::Textual writer(buffer.get_access());
    writer << values[i & 0xF];
    if (!writer.is_valid()) {
      accumulator += 1;
    } else {
      accumulator += writer.get_location();
    }
  }

  Benchmark::prevent_optimization(accumulator);
}

VALIDATION_BENCHMARK(TextualBench, write_floats_x1024) {
  Storage::Vector<R64, 16> values = {
    {1.0, -21.05, 781.012, 1200041.01, 2390.0037, 0.01234567, 890.098, 0.0, -0.000123, 9999.9999,
     3.14159265, -2718.28, 812.99149, 29184.124, 123456789.0, 0.123456789}};

  Count accumulator = 0;
  for (Count i = 0; i < text_batch; i++) {
    Storage::Bytes<12> buffer;
    Writer::Textual writer(buffer.get_access());
    writer << values[i & 0xF];
    if (!writer.is_valid()) {
      accumulator += 1;
    } else {
      accumulator += writer.get_location();
    }
  }

  Benchmark::prevent_optimization(accumulator);
}

static Harness TextualReadBench = {
  .name = "Processing Text",
};

VALIDATION_BENCHMARK(TextualReadBench, read_flags_x1024) {
  Storage::Vector<View::Bytes, 16> values = {
    {"True"_view, "false"_view, "true"_view, "False"_view, "false"_view, "true"_view, "False"_view,
     "True"_view, "true"_view, "false"_view, "true"_view, "False"_view, "tree"_view, "folly"_view,
     "neither"_view, "unknown"_view}};

  Count accumulator = 0;
  for (Count i = 0; i < text_batch; i++) {
    Reader::Textual reader(values[i & 0xF]);
    const auto selected = [](Bool flag) -> Count { return flag ? 1 : 2; };

    const auto missing = [] { return Count(3); };

    accumulator += reader.read_flag().visit(selected, missing);
  }

  Benchmark::prevent_optimization(accumulator);
}

VALIDATION_BENCHMARK(TextualReadBench, read_ints_x1024) {
  Storage::Vector<View::Bytes, 16> values = {
    {"10"_view, "1401"_view, "-120"_view, "987109"_view, "3"_view, "-10"_view, "242"_view,
     "5131"_view, "-2147483648"_view, "2147483647"_view, "-9876543210"_view, "1234567890123"_view,
     "number"_view, "abc"_view, "--42"_view, "12.5"_view}};

  S64 accumulator = 0;
  for (Count i = 0; i < text_batch; i++) {
    Reader::Textual reader(values[i & 0xF]);
    const auto selected = [](S64 value) { return value; };

    const auto missing = [] { return S64(-1); };

    accumulator += reader.read_signed().visit(selected, missing);
  }

  Benchmark::prevent_optimization(accumulator);
}

VALIDATION_BENCHMARK(TextualReadBench, read_floats_x1024) {
  Storage::Vector<View::Bytes, 16> values = {
    {"1.0"_view, "-21.05"_view, "781.012"_view, "1200041.01"_view, "2390.0037"_view,
     "0.01234567"_view, "890.098"_view, "0"_view, "-0.000123"_view, "9999.9999"_view,
     "3.14159265"_view, "-2718.28"_view, "abc"_view, "1.2.3"_view, "xyz"_view, "number"_view}};

  R64 accumulator = 0.0;
  for (Count i = 0; i < text_batch; i++) {
    Reader::Textual reader(values[i & 0xF]);
    const auto selected = [](R64 value) { return value; };

    const auto missing = [] { return R64(-1); };

    accumulator += reader.read_r64().visit(selected, missing);
  }

  Benchmark::prevent_optimization(accumulator);
}
