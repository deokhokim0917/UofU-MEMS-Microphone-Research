/* SPDX-License-Identifier: MIT
 * Four-channel audio capture for the NUCLEO-H753ZI PDM microphone array.
 * DFSDM converts PDM to PCM in hardware. This file removes DC, applies one
 * common gain, keeps the four channels aligned, and buffers samples for USB.
 * Author: Deokho Kim
 */
#include "audio_capture.h"
#ifdef PDM_HOST_TEST
#include "fake_board.h"
#else
#include "main.h"
#endif
#include <string.h>

extern DFSDM_Filter_HandleTypeDef hdfsdm1_filter0, hdfsdm1_filter1;
extern DFSDM_Filter_HandleTypeDef hdfsdm1_filter2, hdfsdm1_filter3;
static DFSDM_Filter_HandleTypeDef *const filters[AUDIO_CHANNELS] = {
  &hdfsdm1_filter0, &hdfsdm1_filter1, &hdfsdm1_filter2, &hdfsdm1_filter3
};

/* D-cache is off in this project, and the linker script places .bss in
 * RAM_D1, which DMA1 can reach. If D-cache is enabled later, put this buffer
 * in a non-cacheable MPU region or invalidate each half before reading it.
 */
__attribute__((aligned(32)))
int32_t audio_dma[AUDIO_CHANNELS][AUDIO_DMA_FRAMES];
volatile AudioDiagnostics audio_diag;

#define RING_FRAMES 4096U       /* Power of two, 32 KiB. */
#define TARGET_FRAMES 192U      /* About 4 ms of buffering. */
static int16_t ring[RING_FRAMES][AUDIO_CHANNELS];
static volatile uint32_t written, read_pos;
static uint8_t ready_mask, batch_half, primed;
static int32_t previous_x[AUDIO_CHANNELS];
static int64_t previous_y_q15[AUDIO_CHANNELS];

/* The DMA and USB interrupts share priority 0, so they cannot preempt each
 * other. Only the capture side writes 'written' and only USB writes
 * 'read_pos'.
 */
static void capture_fault(void)
{
  audio_diag.capture_fault = 1U;
  audio_diag.sync_errors++;
}

static int completed_half_is_safe(uint8_t half)
{
  for (uint32_t ch = 0; ch < AUDIO_CHANNELS; ++ch) {
    uint32_t left = __HAL_DMA_GET_COUNTER(filters[ch]->hdmaReg);
    if (half == 0U) {
      if (left == 0U || left > AUDIO_BLOCK_FRAMES) return 0;
    } else {
      if (left != 0U && left <= AUDIO_BLOCK_FRAMES) return 0;
    }
  }
  return 1;
}

static void process_four_channels(uint8_t half)
{
  int32_t lo[AUDIO_CHANNELS] = {8388607, 8388607, 8388607, 8388607};
  int32_t hi[AUDIO_CHANNELS] = {-8388608, -8388608, -8388608, -8388608};
  uint32_t peak[AUDIO_CHANNELS] = {0};
  uint32_t start = written;
  uint32_t used = start - read_pos;
  uint8_t save = (audio_diag.streaming != 0U);

  if (!completed_half_is_safe(half)) { capture_fault(); return; }
  __DMB();
  if (save && used > RING_FRAMES - AUDIO_BLOCK_FRAMES) {
    /* When the ring is full, the whole block is dropped so the four channels
     * stay aligned. */
    audio_diag.ring_overruns++;
    save = 0U;
  }

  for (uint32_t i = 0; i < AUDIO_BLOCK_FRAMES; ++i) {
    for (uint32_t ch = 0; ch < AUDIO_CHANNELS; ++ch) {
      /* The signed 24-bit DFSDM result is in bits 31:8; the low byte is
       * status. The arithmetic right shift keeps the sign.
       */
      int32_t x = audio_dma[ch][half * AUDIO_BLOCK_FRAMES + i] >> 8;
      if (x < lo[ch]) lo[ch] = x;
      if (x > hi[ch]) hi[ch] = x;

      /* First-order DC blocker: y[n] = x[n] - x[n-1] + a*y[n-1], with
       * a = 32700/32768 (corner near 16 Hz at 48 kHz). The output is kept in
       * Q15 with 64-bit math, so a full-scale input cannot overflow and no
       * rounding offset builds up. Every channel uses the same filter and gain.
       */
      int64_t y_q15 = (int64_t)(x - previous_x[ch]) * 32768
                      + ((previous_y_q15[ch] * 32700) >> 15);
      previous_x[ch] = x;
      previous_y_q15[ch] = y_q15;
      int64_t pcm = (y_q15 * AUDIO_GAIN_NUMERATOR)
                     / (32768LL * AUDIO_GAIN_DENOMINATOR);
      if (pcm > 32767) { pcm = 32767; audio_diag.clipped[ch]++; }
      if (pcm < -32768) { pcm = -32768; audio_diag.clipped[ch]++; }
      uint32_t magnitude = (uint32_t)(pcm < 0 ? -pcm : pcm);
      if (magnitude > peak[ch]) peak[ch] = magnitude;
      if (save) ring[(start + i) & (RING_FRAMES - 1U)][ch] = (int16_t)pcm;
    }
  }
  /* If this interrupt ran late, DMA may already be overwriting this half. */
  if (!completed_half_is_safe(half)) { capture_fault(); return; }
  for (uint32_t ch = 0; ch < AUDIO_CHANNELS; ++ch) {
    audio_diag.raw_min[ch] = lo[ch];
    audio_diag.raw_max[ch] = hi[ch];
    audio_diag.pcm_peak[ch] = peak[ch];
  }
  audio_diag.captured_frames += AUDIO_BLOCK_FRAMES;
  if (save) { __DMB(); written = start + AUDIO_BLOCK_FRAMES; }
  audio_diag.ring_frames = written - read_pos;
}

static void dma_block_ready(DFSDM_Filter_HandleTypeDef *filter, uint8_t half)
{
  if (audio_diag.capture_fault) return;
  uint32_t ch;
  for (ch = 0; ch < AUDIO_CHANNELS; ++ch) if (filter == filters[ch]) break;
  if (ch == AUDIO_CHANNELS) return;
  audio_diag.dma_blocks[ch]++;
  if (half != batch_half || (ready_mask & (1U << ch))) {
    capture_fault(); return;
  }
  ready_mask |= (uint8_t)(1U << ch);
  if (ready_mask == 0x0FU) {
    process_four_channels(half);
    ready_mask = 0U;
    batch_half ^= 1U;
  }
}

void HAL_DFSDM_FilterRegConvHalfCpltCallback(DFSDM_Filter_HandleTypeDef *filter)
{ dma_block_ready(filter, 0U); }
void HAL_DFSDM_FilterRegConvCpltCallback(DFSDM_Filter_HandleTypeDef *filter)
{ dma_block_ready(filter, 1U); }
void HAL_DFSDM_FilterErrorCallback(DFSDM_Filter_HandleTypeDef *filter)
{
  (void)filter;
  audio_diag.dma_errors++;
  audio_diag.capture_fault = 1U;
}

int Audio_CaptureStart(void)
{
  /* Runs once at startup, after MX_DFSDM1_Init and before USB starts. */
  memset((void *)&audio_diag, 0, sizeof audio_diag);
  memset(previous_x, 0, sizeof previous_x);
  memset(previous_y_q15, 0, sizeof previous_y_q15);
  written = read_pos = 0U;
  ready_mask = batch_half = primed = 0U;
  /* Filters 1-3 are armed first (they follow filter 0) and filter 0 is
   * started last, so all four filters start on the same clock edge.
   */
  static const uint8_t order[AUDIO_CHANNELS] = {1, 2, 3, 0};
  for (uint32_t i = 0; i < AUDIO_CHANNELS; ++i) {
    uint8_t ch = order[i];
    if (HAL_DFSDM_FilterRegularStart_DMA(filters[ch], audio_dma[ch],
                                       AUDIO_DMA_FRAMES) != HAL_OK) {
      audio_diag.capture_fault = 1U;
      audio_diag.dma_errors++;
      for (uint32_t j = 0; j < i; ++j)
        (void)HAL_DFSDM_FilterRegularStop_DMA(filters[order[j]]);
      return 0;
    }
  }
  return 1;
}

void Audio_UsbBegin(void)
{
  read_pos = written; /* Start with current sound, not old buffered sound. */
  primed = 0U;
  audio_diag.streaming = 1U;
  audio_diag.ring_frames = 0U;
}
void Audio_UsbEnd(void)
{
  audio_diag.streaming = 0U;
  read_pos = written;
  primed = 0U;
  audio_diag.ring_frames = 0U;
}

uint16_t Audio_MakeUsbPacket(uint8_t *destination, uint8_t muted)
{
  uint32_t available = written - read_pos;
  uint32_t frames = AUDIO_NOMINAL_FRAMES;
  if (!primed && available >= TARGET_FRAMES) primed = 1U;
  if (!primed || audio_diag.capture_fault || !audio_diag.streaming) {
    memset(destination, 0, AUDIO_NOMINAL_FRAMES * AUDIO_FRAME_BYTES);
    audio_diag.priming_packets++;
    return AUDIO_NOMINAL_FRAMES * AUDIO_FRAME_BYTES;
  }

  /* The USB frame clock and the microphone clock are independent. To keep
   * the ring near its target, occasionally send 47 or 49 frames instead of
   * 48. No samples are added or dropped, and the channels stay together.
   */
  if (available > TARGET_FRAMES + AUDIO_BLOCK_FRAMES) frames++;
  else if (available < TARGET_FRAMES - AUDIO_BLOCK_FRAMES) frames--;
  if (available < frames) {
    audio_diag.usb_underruns++;
    primed = 0U;
    memset(destination, 0, AUDIO_NOMINAL_FRAMES * AUDIO_FRAME_BYTES);
    return AUDIO_NOMINAL_FRAMES * AUDIO_FRAME_BYTES;
  }
  uint32_t pos = read_pos;
  for (uint32_t i = 0; i < frames; ++i) {
    for (uint32_t ch = 0; ch < AUDIO_CHANNELS; ++ch) {
      uint16_t sample = muted ? 0U : (uint16_t)ring[(pos+i) & (RING_FRAMES-1U)][ch];
      *destination++ = (uint8_t)sample;
      *destination++ = (uint8_t)(sample >> 8);
    }
  }
  __DMB();
  read_pos = pos + frames;
  audio_diag.ring_frames = written - read_pos;
  return (uint16_t)(frames * AUDIO_FRAME_BYTES);
}
