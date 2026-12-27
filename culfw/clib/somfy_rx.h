/*
 * Somfy RTS receiver (addition to a-culfw)
 *
 * This program is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation; either version 2 of the License, or (at your option) any later
 * version.
 */
#ifndef _SOMFY_RX_H
#define _SOMFY_RX_H

#include <stdint.h>

#define SOMFY_RX_FRAME_SIZE 7

// Time base of somfy_rx_edge: the free running cycle counter of the CPU.
// It wraps at 2^32, so only differences are divided.
#ifndef SOMFY_RX_TICKS_PER_US
#define SOMFY_RX_TICKS_PER_US 72         // STM32F103 with 72 MHz
#endif

typedef struct {
  // pulse assembly with glitch filter
  uint32_t last_edge;                    // time of the last edge [ticks]
  uint32_t pend_start;                   // start of the pending pulse [ticks]
  uint32_t pend_len;                     // length of the pending pulse, 0: none
  uint8_t  pend_level;
  uint8_t  merging;
  // decoder
  uint8_t  state;
  uint8_t  sync;                         // hardware sync pulses seen
  uint8_t  bits;                         // bits received
  uint8_t  prev_bit;
  uint8_t  half;                         // first half of a symbol is waiting
  uint8_t  raw[SOMFY_RX_FRAME_SIZE];
  // result, handed from the interrupt to the main loop
  volatile uint8_t ready;
  uint8_t  frame[SOMFY_RX_FRAME_SIZE];   // still obfuscated
} somfy_rx_t;

/* Feed one edge: level AFTER the edge, time in ticks (may wrap). Interrupt context. */
void somfy_rx_edge(somfy_rx_t *rx, uint8_t level, uint32_t now);

/* Deobfuscate src to dst, returns 1 if the checksum is correct. */
uint8_t somfy_rx_decode(const uint8_t *src, uint8_t *dst);

#endif
