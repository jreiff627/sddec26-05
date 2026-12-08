////////////////////////////////////////
// DShot600 receiver: framing and decode
//
// The DMA captures every edge of the DShot line (TIM3 CH1, both edges) into a
// circular ring of DSHOT_RING_LEN timestamps. Nothing here assumes ring[0] is
// the start of a frame. Every frame is located from the idle gap that ends it
// (or starts it), so the receiver re-synchronises on every frame: a missed or
// extra edge costs at most one frame instead of shifting every frame after it.
//
// Pure C, no HAL: also builds on a PC for testing.
////////////////////////////////////////
#ifndef DSHOT_H_
#define DSHOT_H_

#include <stdint.h>

#define DSHOT_TIMER_HZ          64000000UL  // TIM3 kernel clock, prescaler 0 (must equal SYSCLK_HZ)
#define DSHOT_KBAUD             600UL

#define DSHOT_BIT_TICKS         (DSHOT_TIMER_HZ / (DSHOT_KBAUD * 1000UL))  // 106
#define DSHOT_THRESHOLD_TICKS   ((DSHOT_BIT_TICKS * 9UL) / 16UL)           // 59: T0H 40, T1H 80
#define DSHOT_MIN_HIGH_TICKS    (DSHOT_BIT_TICKS / 4UL)                    // 26
#define DSHOT_MAX_HIGH_TICKS    ((DSHOT_BIT_TICKS * 7UL) / 8UL)            // 92
#define DSHOT_MIN_BIT_TICKS     ((DSHOT_BIT_TICKS * 3UL) / 4UL)            // 79: rise to next rise
#define DSHOT_MAX_BIT_TICKS     ((DSHOT_BIT_TICKS * 5UL) / 4UL)            // 132
#define DSHOT_GAP_TICKS         (DSHOT_BIT_TICKS * 2UL)                    // 212: longer than any
                                                                           // interval inside a frame
// The 16-bit capture timer wraps every 1.024 ms. A frame gap that is within
// DSHOT_GAP_TICKS of a multiple of 65536 ticks would not be seen as a gap; those
// frames are dropped (never mis-decoded). Any frame rate of 1 kHz or more is fine.

#define DSHOT_EDGES             32u          // 16 bits x (rise + fall)
#define DSHOT_RING_LEN          64u          // DMA ring: two frames. Must be exactly 2 * DSHOT_EDGES.

#define DSHOT_SIGNAL_TIMEOUT_MS 100u         // no valid frame for this long -> throttle 0

// Find the newest complete frame in the ring.
//   ring : the DMA ring (DSHOT_RING_LEN entries)
//   w    : ring index the DMA will write next (from CNDTR)
//   edges: receives the frame's 32 edge timestamps, oldest first
//   oldest_rel: how many slots after w the oldest slot that was read sits. If the
//          DMA writes more than this many edges while the caller is reading, the
//          copy may be torn and must be discarded.
// Returns 1 if a frame boundary was found, 0 if not (noise, lost edges).
uint8_t  DShot_FindLatest(const volatile uint16_t *ring, uint32_t w,
                          uint16_t edges[DSHOT_EDGES], uint32_t *oldest_rel);

// Check timing of all 16 bits and the CRC. Returns 1 and the 16-bit frame
// (11 bits throttle, 1 telemetry, 4 CRC) if valid, 0 otherwise.
uint8_t  DShot_Decode(const uint16_t edges[DSHOT_EDGES], uint16_t *frame);

uint16_t DShot_Crc(uint16_t value12);

#endif /* DSHOT_H_ */
