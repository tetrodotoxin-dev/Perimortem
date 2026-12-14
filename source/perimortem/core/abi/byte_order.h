// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_BYTE_ORDER_H
#define PERIMORTEM_CORE_BYTE_ORDER_H

// Selects the order used for values in a Binary stream. Native follows the host's byte order.
enum perimortem_byte_order {
  PERIMORTEM_BYTE_ORDER_LITTLE = 0,
  PERIMORTEM_BYTE_ORDER_BIG = 1,
  PERIMORTEM_BYTE_ORDER_NATIVE = 2,
};

#endif
