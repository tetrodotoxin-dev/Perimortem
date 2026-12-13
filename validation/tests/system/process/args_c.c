// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/process/args_c.h"

#include "perimortem/system/abi/process/args.h"
#include "perimortem/system/abi/process/thread.h"

static U32 observe(const perimortem_process_args* args) {
  const U8 name[] = "output";
  const U8 expected[] = "12";
  const perimortem_view_bytes key = {name, sizeof(name) - 1};

  const perimortem_view_bytes text = {expected, sizeof(expected) - 1};

  if (!perimortem_process_args_is_valid(args)) {
    return 1;
  }

  const Count count = perimortem_process_args_query_count(args, key);
  const perimortem_option_view_bytes empty = perimortem_process_args_query(args, key, 0);
  const perimortem_option_view_bytes missing = perimortem_process_args_query(args, key, 1);
  if (count != 1 || !empty.data || empty.size != 0 || missing.data || missing.size != 0) {
    return 2;
  }

  const Count positional_count = perimortem_process_args_get_positional_count(args);
  const perimortem_option_view_bytes positional = perimortem_process_args_get_positional(args, 0);
  const perimortem_option_view_bytes outside = perimortem_process_args_get_positional(args, 1);
  const perimortem_view_bytes received = {positional.data, positional.size};

  const U8 matches = positional.data && perimortem_view_bytes_equal(received, text);
  if (positional_count != 1 || !matches || outside.data || outside.size != 0) {
    return 3;
  }

  return 0;
}

static void parse_on_worker(void* context) {
  perimortem_process_args** result = context;
  const U8 name[] = "output";
  const U8 positional[] = "12";
  const U8 program[] = "demo";
  const U8 option[] = "--output=";
  const perimortem_view_bytes arguments[] = {
    {program, sizeof(program) - 1},
    {option, sizeof(option) - 1},
    {positional, sizeof(positional) - 1}};

  const perimortem_process_args_option options[] = {
    {.name = {name, sizeof(name) - 1}, .rule = {PERIMORTEM_PROCESS_ARGS_TEXT, 1, 0}}};

  const perimortem_process_args_config config = {
    .options = options, .option_count = 1, .positional = {PERIMORTEM_PROCESS_ARGS_UNSIGNED, 1, 0}};

  *result = perimortem_process_args_create(arguments, 3, config);
}

U32 perimortem_validation_args(void) {
  perimortem_process_args* args = nullptr;
  perimortem_process_thread worker;
  const perimortem_view_bytes name = {nullptr, 0};

  const U8 started = perimortem_process_thread_start(name, parse_on_worker, &args, &worker);
  if (started != PERIMORTEM_PROCESS_THREAD_STARTED) {
    return 6;
  }

  perimortem_process_thread_join(&worker);

  U32 status = observe(args);
  const perimortem_view_bytes help = perimortem_process_args_get_help(args);
  const perimortem_view_bytes cached = perimortem_process_args_get_help(args);
  if (status == 0 && (!help.data || help.size == 0 || help.data != cached.data)) {
    status = 4;
  }

  perimortem_process_args_destroy(args);

  const perimortem_process_args_config empty = {0};

  const perimortem_view_bytes invalid[] = {{nullptr, 1}};

  args = perimortem_process_args_create(invalid, 1, empty);
  if (args) {
    perimortem_process_args_destroy(args);
    return 5;
  }

  perimortem_process_args_destroy(nullptr);
  return status;
}
