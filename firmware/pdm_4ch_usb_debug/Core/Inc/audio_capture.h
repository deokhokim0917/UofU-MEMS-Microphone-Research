/* SPDX-License-Identifier: MIT
 * Four-channel capture interface. One frame is four simultaneous samples:
 * mic 1, mic 2, mic 3 and mic 4.
 * Author: Deokho Kim
 */
#ifndef AUDIO_CAPTURE_H
#define AUDIO_CAPTURE_H
#include <stdint.h>

#define AUDIO_CHANNELS          4U
#define AUDIO_RATE_HZ           48000U
#define AUDIO_BLOCK_FRAMES      48U   /* A DMA half-buffer lasts 1 ms. */
#define AUDIO_DMA_FRAMES        (2U * AUDIO_BLOCK_FRAMES)
#define AUDIO_NOMINAL_FRAMES    48U   /* Per USB full-speed frame (1 ms). */
#define AUDIO_MAX_USB_FRAMES    49U   /* Allow independent audio/USB clocks. */
#define AUDIO_FRAME_BYTES       (AUDIO_CHANNELS * 2U)
#define AUDIO_MAX_PACKET_BYTES  (AUDIO_MAX_USB_FRAMES * AUDIO_FRAME_BYTES)

/* Fixed gain, the same for every channel. This is a starting scale, not a
 * calibration. A larger numerator is louder but clips sooner.
 */
#define AUDIO_GAIN_NUMERATOR    1
#define AUDIO_GAIN_DENOMINATOR  4

typedef struct {
  uint32_t dma_blocks[AUDIO_CHANNELS];
  int32_t raw_min[AUDIO_CHANNELS];
  int32_t raw_max[AUDIO_CHANNELS];
  uint32_t pcm_peak[AUDIO_CHANNELS];
  uint32_t clipped[AUDIO_CHANNELS];
  uint32_t captured_frames;
  uint32_t ring_frames;
  uint32_t ring_overruns;
  uint32_t usb_underruns;
  uint32_t sync_errors;
  uint32_t dma_errors;
  uint32_t capture_fault; /* Sticky. Reset the board to restart after a fault. */
  uint32_t streaming;
  uint32_t priming_packets;
} AudioDiagnostics;

extern volatile AudioDiagnostics audio_diag;
/* Global so it can be watched in the debugger. It is placed in RAM_D1
 * because DMA1 cannot reach DTCM. */
extern int32_t audio_dma[AUDIO_CHANNELS][AUDIO_DMA_FRAMES];

int Audio_CaptureStart(void);
void Audio_UsbBegin(void);
void Audio_UsbEnd(void);
/* Returns byte count; writes little-endian interleaved signed PCM16. */
uint16_t Audio_MakeUsbPacket(uint8_t *destination, uint8_t muted);
#endif
