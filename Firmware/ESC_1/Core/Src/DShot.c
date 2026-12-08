////////////////////////////////////////
// DShot600 receiver: framing and decode
//
// See DShot.h. Why this exists: DShot's 4-bit CRC is the XOR of the frame's
// four nibbles, so ANY rotation of a valid frame by whole bits is also valid
// (and so is its bit-inverse). A receiver that assumes the first captured edge
// is the start of a frame therefore accepts a wrong throttle with a good CRC
// as soon as its capture is shifted by one bit. The frame boundary has to come
// from timing, not from the CRC.
////////////////////////////////////////

#include "DShot.h"

/* This runs in the DMA interrupt on every frame. Build it optimised even when
 * the rest of the project is at -O0, where these loops are several times slower. */
#if defined(__GNUC__) && !defined(__OPTIMIZE__)
#pragma GCC optimize ("O2")
#endif

#define RING_MASK  (DSHOT_RING_LEN - 1u)

#if (DSHOT_RING_LEN != (2u * DSHOT_EDGES)) || ((DSHOT_RING_LEN & RING_MASK) != 0u)
#error "DSHOT_RING_LEN must be 2 * DSHOT_EDGES and a power of two"
#endif


uint16_t DShot_Crc(uint16_t value12)
{
	return (uint16_t)((value12 ^ (value12 >> 4) ^ (value12 >> 8)) & 0x0Fu);
}


//////////////////////////////////////////////////////////////
/// Function: DShot_FindLatest
///
/// Ring positions are counted relative to w: rel 63 is the newest edge,
/// rel 0 the oldest (and the next one the DMA overwrites).
///
/// The callback runs every 32 edges, so the newest 32 edges hold the end of
/// one frame and possibly the start of the next. Search them, newest first,
/// for the idle gap between frames:
///   gap before rel 32 : rel 32..63 is a frame that has just finished.
///   gap before rel g  : rel g..63 is a frame still arriving, and the frame
///     (g > 32)          before it is rel g-32..g-1, ending at the gap.
///   no gap            : edges were lost or added, or noise. Drop it.
///
/// While the caller reads, the DMA keeps writing from rel 0 upward. In the
/// second case the frame still arriving fills rel 0..g-33, then the line goes
/// idle, so rel g-32 and up are safe for a whole inter-frame gap.
///////////////////////////////////////////////////////////////
uint8_t DShot_FindLatest(const volatile uint16_t *ring, uint32_t w,
                         uint16_t edges[DSHOT_EDGES], uint32_t *oldest_rel)
{
	uint32_t g;
	uint32_t start;

	uint16_t after = ring[(w + DSHOT_RING_LEN - 1u) & RING_MASK];   // newest edge
	for (g = DSHOT_RING_LEN - 1u; g >= DSHOT_EDGES; g--)
	{
		const uint16_t before = ring[(w + g - 1u) & RING_MASK];
		if ((uint16_t)(after - before) > DSHOT_GAP_TICKS)
		{
			break;                          // gap between rel g-1 and rel g
		}
		after = before;
	}

	if (g < DSHOT_EDGES)
	{
		return 0u;
	}

	if (g == DSHOT_EDGES)
	{
		start       = DSHOT_EDGES;          // frame after the gap, just completed
		*oldest_rel = DSHOT_EDGES - 1u;     // the edge before the gap was read too
	}
	else
	{
		start       = g - DSHOT_EDGES;      // frame that ends at the gap
		*oldest_rel = start;
	}

	for (uint32_t i = 0u; i < DSHOT_EDGES; i++)
	{
		edges[i] = ring[(w + start + i) & RING_MASK];
	}
	return 1u;
}


//////////////////////////////////////////////////////////////
/// Function: DShot_Decode
///
/// Every bit must look like a DShot bit before the CRC is even looked at:
/// high time between T/4 and 7T/8, and rise-to-next-rise between 3T/4 and
/// 5T/4. A glitch edge or a missing edge breaks one of these. All arithmetic
/// is uint16_t, so a timer wrap inside the frame is harmless.
///////////////////////////////////////////////////////////////
uint8_t DShot_Decode(const uint16_t edges[DSHOT_EDGES], uint16_t *frame)
{
	uint16_t v = 0u;

	for (uint32_t i = 0u; i < 16u; i++)
	{
		const uint16_t rise = edges[2u * i];
		const uint16_t high = (uint16_t)(edges[(2u * i) + 1u] - rise);

		if ((high < DSHOT_MIN_HIGH_TICKS) || (high > DSHOT_MAX_HIGH_TICKS))
		{
			return 0u;
		}
		if (i < 15u)
		{
			const uint16_t bit_time = (uint16_t)(edges[(2u * i) + 2u] - rise);
			if ((bit_time < DSHOT_MIN_BIT_TICKS) || (bit_time > DSHOT_MAX_BIT_TICKS))
			{
				return 0u;
			}
		}
		v = (uint16_t)((v << 1) | ((high >= DSHOT_THRESHOLD_TICKS) ? 1u : 0u));
	}

	if (DShot_Crc((uint16_t)(v >> 4)) != (v & 0x0Fu))
	{
		return 0u;
	}

	*frame = v;
	return 1u;
}
