/* SPDX-License-Identifier: MIT
 * USB audio class interface for the four-channel microphone.
 * Author: Deokho Kim
 */
#ifndef USBD_PDM_AUDIO_H
#define USBD_PDM_AUDIO_H
#include "usbd_def.h"
#include "audio_capture.h"

#define PDM_AUDIO_EP 0x81U
typedef struct {
  uint32_t configured;
  uint32_t alternate;
  uint32_t muted;
  uint32_t packets_sent;
  uint32_t bytes_sent;
  uint32_t incomplete_packets;
  uint32_t transmit_errors;
  uint32_t recoveries;
  uint32_t last_packet_bytes;
  uint32_t sof_count;
} UsbAudioDiagnostics;
extern volatile UsbAudioDiagnostics usb_audio_diag;
/* Set at boot if the user button is held: send silence (USB test mode). */
extern volatile uint32_t usb_test_silence;
extern USBD_ClassTypeDef USBD_PDM_AUDIO;
void PDM_AUDIO_Suspend(USBD_HandleTypeDef *dev);
void PDM_AUDIO_Resume(USBD_HandleTypeDef *dev);
#endif
