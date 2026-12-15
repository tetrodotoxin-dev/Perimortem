// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/filesystem/file_c.h"

#include "perimortem/memory/abi/container/bytes.h"
#include "perimortem/system/abi/filesystem/file.h"

typedef struct file_buffer {
  U8 bytes[64];
  Count capacity;
  Count size;
  U8 refuse_empty;
} file_buffer;

static void clear_file_buffer(void* context) {
  file_buffer* storage = context;
  storage->size = 0;
}

static Count file_buffer_size(const void* context) {
  const file_buffer* buffer = context;
  return buffer->size;
}

static perimortem_option_access_bytes resize_file_buffer(void* context, Count size) {
  file_buffer* buffer = context;
  if (size > buffer->capacity || (size == 0 && buffer->refuse_empty)) {
    return (perimortem_option_access_bytes){0};
  }

  buffer->size = size;
  return perimortem_access_bytes_create(buffer->bytes, size);
}

static U8 read_into_bytes(perimortem_filesystem_view_path source, perimortem_view_bytes expected) {
  perimortem_allocator allocator = perimortem_allocator_arena();
  perimortem_bytes bytes;
  const U8 initialized = perimortem_bytes_initialize(&bytes, allocator);
  if (!initialized) {
    perimortem_allocator_destroy(&allocator);
    return 0;
  }

  const perimortem_resizable_bytes output = perimortem_bytes_get_resizable(&bytes);
  const perimortem_option_view_bytes read = perimortem_filesystem_file_read(source, output);
  const perimortem_view_bytes stored = perimortem_bytes_get_view(&bytes);
  const U8 equal = perimortem_view_bytes_equal(stored, expected);
  const U8 valid = read.data && read.data == stored.data && read.size == stored.size && equal;
  perimortem_bytes_destroy(&bytes);
  perimortem_allocator_destroy(&allocator);
  return valid;
}

U32 perimortem_validation_file_io(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination,
    perimortem_view_bytes contents) {
  if (!perimortem_filesystem_file_append(contents, source)) {
    return 1;
  }

  const perimortem_view_bytes invalid = {nullptr, 1};

  if (perimortem_filesystem_file_write(invalid, source)) {
    return 2;
  }

  const U8 empty_byte = 0;
  const perimortem_view_bytes empty = {&empty_byte, 0};

  file_buffer buffer = {.capacity = sizeof(buffer.bytes)};

  const perimortem_resizable_bytes output = {
    .context = &buffer,
    .resize = resize_file_buffer,
    .forgetful_resize = resize_file_buffer,
    .get_size = file_buffer_size,
    .clear = clear_file_buffer};

  const perimortem_option_view_bytes first = perimortem_filesystem_file_read(source, output);
  const perimortem_view_bytes received = {first.data, first.size};

  const U8 equal = first.data && perimortem_view_bytes_equal(received, contents);
  if (!equal || first.data != buffer.bytes || buffer.size != contents.size) {
    return 3;
  }

  if (!read_into_bytes(source, contents)) {
    return 12;
  }

  buffer.capacity = 0;

  const perimortem_option_view_bytes refused = perimortem_filesystem_file_read(source, output);
  if (refused.data || refused.size || buffer.size != contents.size) {
    return 4;
  }

  if (!perimortem_filesystem_file_copy(source, destination)) {
    return 5;
  }

  if (!perimortem_filesystem_file_write(empty, source)) {
    return 6;
  }

  buffer.refuse_empty = 1;

  const perimortem_option_view_bytes refused_empty =
      perimortem_filesystem_file_read(source, output);
  if (refused_empty.data || refused_empty.size || buffer.size != contents.size) {
    return 11;
  }

  buffer.refuse_empty = 0;

  const perimortem_option_view_bytes cleared = perimortem_filesystem_file_read(source, output);
  if (!cleared.data || cleared.size != 0 || buffer.size != 0) {
    return 7;
  }

  if (!read_into_bytes(source, empty)) {
    return 13;
  }

  if (!perimortem_filesystem_file_remove(source)) {
    return 8;
  }

  const perimortem_option_view_bytes missing = perimortem_filesystem_file_read(source, output);
  if (missing.data || missing.size != 0) {
    return 9;
  }

  if (perimortem_filesystem_file_copy(source, destination)) {
    return 10;
  }

  return 0;
}
