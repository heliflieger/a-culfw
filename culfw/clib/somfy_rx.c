/*
 * Somfy RTS receiver (addition to a-culfw)
 *
 * Decodes RTS frames (56 bit, manchester coded) from the edges of the CC1101
 * data pin. It works next to the other SlowRF decoders and does not touch them.
 * No hardware access here, so the decoder can be tested on a PC.
 *
 * Air format: hardware sync (4 or 14 pulses of ~2500us), software sync
 * (~4600us high, one half symbol low), 56 bits, symbol ~1240us,
 * 0 = high->low, 1 = low->high.
 *
 * This program is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation; either version 2 of the License, or (at your option) any later
 * version.
 */
#include "somfy_rx.h"

#define GLITCH_US     120                // shorter pulses are ignored
#define HALF_MIN      400
#define HALF_MAX      930                // half symbol: 400 .. 930
#define FULL_MAX      1650               // full symbol: 930 .. 1650
#define HWSYNC_MIN    1900
#define HWSYNC_MAX    3200
#define SWSYNC_MIN    3700
#define SWSYNC_MAX    6000
#define HWSYNC_COUNT  3                  // the first frame has only 4 pulses

enum { RX_SYNC = 0, RX_DATA };

static void rx_restart(somfy_rx_t *rx)
{
  rx->state = RX_SYNC;
  rx->sync = 0;
}

static void rx_bit(somfy_rx_t *rx)
{
  uint8_t i = rx->bits >> 3;
  rx->raw[i] = (uint8_t)((rx->raw[i] << 1) | rx->prev_bit);

  if (++rx->bits == SOMFY_RX_FRAME_SIZE * 8) {
    if (!rx->ready) {                    // main loop has fetched the last one
      for (i = 0; i < SOMFY_RX_FRAME_SIZE; i++)
        rx->frame[i] = rx->raw[i];
      rx->ready = 1;
    }
    rx_restart(rx);
  }
}

static void rx_pulse(somfy_rx_t *rx, uint8_t level, uint32_t len)
{
  if (rx->state == RX_DATA) {
    if (len >= HALF_MIN && len < HALF_MAX) {
      if (rx->half) {
        rx->half = 0;
        rx_bit(rx);                      // same bit as before
      } else {
        rx->half = 1;
      }
      return;
    }
    if (len >= HALF_MAX && len < FULL_MAX && !rx->half) {
      rx->prev_bit ^= 1;
      rx_bit(rx);
      return;
    }
    rx_restart(rx);                      // may already be the next sync
  }

  if (len >= HWSYNC_MIN && len <= HWSYNC_MAX) {
    if (rx->sync < 255)
      rx->sync++;
  } else if (level && rx->sync >= HWSYNC_COUNT &&
             len >= SWSYNC_MIN && len <= SWSYNC_MAX) {
    rx->state = RX_DATA;
    rx->bits = 0;
    rx->half = 0;                        // the low half symbol follows
    rx->prev_bit = 0;
  } else {
    rx->sync = 0;
  }
}

void somfy_rx_edge(somfy_rx_t *rx, uint8_t level, uint32_t now)
{
  uint32_t start = rx->last_edge;
  uint32_t len = (now - start) / SOMFY_RX_TICKS_PER_US;
  uint8_t  l = !level;                   // level of the pulse that just ended

  rx->last_edge = now;

  if (len < GLITCH_US) {
    rx->merging = 1;
    return;
  }

  if (rx->merging && rx->pend_len && rx->pend_level == l) {
    // the pulse goes on after a glitch
    rx->pend_len = (now - rx->pend_start) / SOMFY_RX_TICKS_PER_US;
  } else {
    if (rx->pend_len)
      rx_pulse(rx, rx->pend_level, rx->pend_len);
    rx->pend_start = start;
    rx->pend_len = len;
    rx->pend_level = l;
  }
  rx->merging = 0;
}

uint8_t somfy_rx_decode(const uint8_t *src, uint8_t *dst)
{
  uint8_t cks = 0;
  for (uint8_t i = 0; i < SOMFY_RX_FRAME_SIZE; i++) {
    dst[i] = i ? src[i] ^ src[i-1] : src[0];
    cks ^= dst[i] ^ (dst[i] >> 4);
  }
  return (cks & 0x0F) == 0;
}
