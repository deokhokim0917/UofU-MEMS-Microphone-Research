/* SPDX-License-Identifier: MIT
 * USB Audio Class 1.0 capture device for the ST USB device library.
 * Four channels, 16-bit PCM, 48 kHz. Interface 1 alternate setting 0 is idle
 * and setting 1 streams; the PC switches between them when a recording
 * program opens or closes the microphone.
 * Author: Deokho Kim
 */
#include "usbd_pdm_audio.h"
#include "usbd_ctlreq.h"
#include "usbd_ioreq.h"
#include <string.h>

#define CONFIG_BYTES 112U
#define AC_BYTES 42U
#define EP_NUMBER (PDM_AUDIO_EP & 0x7FU)
#define SET_CUR 0x01U
#define GET_CUR 0x81U
#define GET_MIN 0x82U
#define GET_MAX 0x83U
#define GET_RES 0x84U

/* Descriptor bytes in the order defined by the USB Audio 1.0 specification.
 * Channel config 0x0033 (FL, FR, BL, BR) is only a label for mic 1 to 4.
 * The board is self-powered from CN1 (ST-LINK); CN13 carries the audio.
 */
__attribute__((aligned(4))) static uint8_t configuration[] = {
  /* Configuration: 112 bytes, 2 interfaces, self-powered, 2 mA from CN13. */
  9, 2, CONFIG_BYTES, 0, 2, 1, 0, 0xC0, 1,
  /* Interface 0: AudioControl, UAC1. */
  9, 4, 0, 0, 0, 1, 1, 0, 0,
  /* AC header: UAC 1.00, 42 class-specific bytes, AS interface 1. */
  9, 0x24, 1, 0x00, 0x01, AC_BYTES, 0, 1, 1,
  /* Input terminal ID 1: microphone (0x0201), 4 channels. */
  12, 0x24, 2, 1, 0x01, 0x02, 0, 4, 0x33, 0x00, 0, 0,
  /* Feature unit ID 2, source 1: master mute only. No per-channel controls. */
  12, 0x24, 6, 2, 1, 1, 1, 0, 0, 0, 0, 0,
  /* Output terminal ID 3: USB streaming (0x0101), source feature unit 2. */
  9, 0x24, 3, 3, 0x01, 0x01, 0, 2, 0,
  /* Interface 1, alt 0: idle, no endpoints. */
  9, 4, 1, 0, 0, 1, 2, 0, 0,
  /* Interface 1, alt 1: streaming, one IN endpoint. */
  9, 4, 1, 1, 1, 1, 2, 0, 0,
  /* AS general: terminal 3, 1-frame delay, PCM format 0x0001. */
  7, 0x24, 1, 3, 1, 1, 0,
  /* Type I, 4 channels, 2 bytes/sample, 16 valid bits, one rate: 48000. */
  11, 0x24, 2, 1, 4, 2, 16, 1, 0x80, 0xBB, 0x00,
  /* Isochronous asynchronous IN endpoint, 392 bytes max (49 x 4 x 2),
   * polled every 1 ms.
   */
  9, 5, PDM_AUDIO_EP, 0x05, 0x88, 0x01, 1, 0, 0,
  /* CS endpoint: sampling frequency control, no pitch control, no lock delay. */
  7, 0x25, 1, 1, 0, 0, 0
};
_Static_assert(sizeof configuration == CONFIG_BYTES, "USB total length");
_Static_assert(AUDIO_MAX_PACKET_BYTES == 392U, "Descriptor packet size");
_Static_assert(AUDIO_CHANNELS == 4U && AUDIO_RATE_HZ == 48000U,
               "Update descriptors if changing audio format");

typedef struct {
  uint8_t alt, opened, busy, suspended, mute, pending;
  /* The STM32 USB FIFO driver reads 32-bit words from this buffer. */
  __attribute__((aligned(4))) uint8_t control[4];
  USBD_SetupReqTypedef saved_request;
  uint32_t submitted_sof;
  uint16_t submitted_bytes;
} AudioUsbState;
static AudioUsbState state;
/* Word-aligned because the USB FIFO driver reads 32-bit words. */
__attribute__((aligned(4))) static uint8_t packet[AUDIO_MAX_PACKET_BYTES];
volatile UsbAudioDiagnostics usb_audio_diag;
volatile uint32_t usb_test_silence;

static uint8_t fail(USBD_HandleTypeDef *dev, USBD_SetupReqTypedef *request)
{
  USBD_CtlError(dev, request);
  return USBD_FAIL;
}

static void close_stream(USBD_HandleTypeDef *dev)
{
  Audio_UsbEnd();
  if (state.opened) {
    (void)USBD_LL_CloseEP(dev, PDM_AUDIO_EP);
    (void)USBD_LL_FlushEP(dev, PDM_AUDIO_EP);
  }
  dev->ep_in[EP_NUMBER].is_used = 0U;
  state.opened = state.busy = 0U;
}

static uint8_t open_stream(USBD_HandleTypeDef *dev)
{
  if (USBD_LL_OpenEP(dev, PDM_AUDIO_EP, USBD_EP_TYPE_ISOC,
                    AUDIO_MAX_PACKET_BYTES) != USBD_OK) {
    usb_audio_diag.transmit_errors++;
    return USBD_FAIL;
  }
  dev->ep_in[EP_NUMBER].is_used = 1U;
  dev->ep_in[EP_NUMBER].bInterval = 1U;
  state.opened = 1U;
  state.busy = 0U;
  Audio_UsbBegin();
  return USBD_OK;
}

static void queue_packet(USBD_HandleTypeDef *dev)
{
  if (!state.opened || state.busy || state.suspended || state.alt != 1U ||
      dev->dev_state != USBD_STATE_CONFIGURED) return;
  uint16_t bytes;
  if (usb_test_silence) {
    bytes = AUDIO_NOMINAL_FRAMES * AUDIO_FRAME_BYTES;
    memset(packet, 0, bytes);
  } else {
    bytes = Audio_MakeUsbPacket(packet, state.mute);
  }
  state.busy = 1U;
  state.submitted_sof = usb_audio_diag.sof_count;
  state.submitted_bytes = bytes;
  usb_audio_diag.last_packet_bytes = bytes;
  if (USBD_LL_Transmit(dev, PDM_AUDIO_EP, packet, bytes) != USBD_OK) {
    state.busy = 0U;
    usb_audio_diag.transmit_errors++;
  }
}

static uint8_t init(USBD_HandleTypeDef *dev, uint8_t cfg)
{
  (void)cfg;
  memset(&state, 0, sizeof state);
  dev->pClassData = &state;
  dev->pClassDataCmsit[dev->classId] = &state;
  usb_audio_diag.configured = 1U;
  usb_audio_diag.alternate = usb_audio_diag.muted = 0U;
  Audio_UsbEnd();
  return USBD_OK;
}
static uint8_t deinit(USBD_HandleTypeDef *dev, uint8_t cfg)
{
  (void)cfg;
  close_stream(dev);
  memset(&state, 0, sizeof state);
  dev->pClassData = NULL;
  dev->pClassDataCmsit[dev->classId] = NULL;
  usb_audio_diag.configured = usb_audio_diag.alternate = 0U;
  return USBD_OK;
}

static uint8_t setup(USBD_HandleTypeDef *dev, USBD_SetupReqTypedef *req)
{
  state.pending = 0U;
  if ((req->bmRequest & USB_REQ_TYPE_MASK) == USB_REQ_TYPE_STANDARD) {
    if ((req->bmRequest & 0x1FU) != USB_REQ_RECIPIENT_INTERFACE || req->wIndex > 1U)
      return fail(dev, req);
    switch (req->bRequest) {
    case USB_REQ_GET_STATUS:
      if (req->bmRequest != 0x81U || req->wValue != 0U || req->wLength != 2U)
        return fail(dev, req);
      state.control[0] = state.control[1] = 0U;
      return (uint8_t)USBD_CtlSendData(dev, state.control, 2U);
    case USB_REQ_GET_INTERFACE:
      if (req->bmRequest != 0x81U || req->wValue != 0U || req->wLength != 1U)
        return fail(dev, req);
      state.control[0] = req->wIndex == 1U ? state.alt : 0U;
      return (uint8_t)USBD_CtlSendData(dev, state.control, 1U);
    case USB_REQ_SET_INTERFACE:
      if (req->bmRequest != 0x01U || req->wLength != 0U || req->wValue > 1U ||
          (req->wIndex == 0U && req->wValue != 0U) ||
          dev->dev_state != USBD_STATE_CONFIGURED) return fail(dev, req);
      if (req->wIndex == 0U) return USBD_OK;
      close_stream(dev);
      state.alt = (uint8_t)req->wValue;
      usb_audio_diag.alternate = state.alt;
      if (state.alt == 1U && open_stream(dev) != USBD_OK) {
        state.alt = 0U;
        usb_audio_diag.alternate = 0U;
        return fail(dev, req);
      }
      /* Core sends the control status reply. First SOF seeds audio transfer. */
      return USBD_OK;
    default:
      return fail(dev, req);
    }
  }

  /* Feature unit 2 on AudioControl interface 0, MUTE control, master channel. */
  if ((req->bmRequest == 0x21U || req->bmRequest == 0xA1U) &&
      req->wIndex == 0x0200U && req->wValue == 0x0100U && req->wLength == 1U) {
    if (req->bmRequest == 0xA1U && req->bRequest == GET_CUR) {
      state.control[0] = state.mute;
      return (uint8_t)USBD_CtlSendData(dev, state.control, 1U);
    }
    if (req->bmRequest == 0x21U && req->bRequest == SET_CUR) {
      state.pending = 1U;
      state.saved_request = *req;
      return (uint8_t)USBD_CtlPrepareRx(dev, state.control, 1U);
    }
  }

  /* Endpoint sampling frequency. Only 48 kHz is supported, so a request for
   * any other rate is rejected.
   */
  if ((req->bmRequest == 0x22U || req->bmRequest == 0xA2U) &&
      req->wIndex == PDM_AUDIO_EP && req->wValue == 0x0100U && req->wLength == 3U) {
    if (req->bmRequest == 0xA2U && (req->bRequest == GET_CUR ||
        req->bRequest == GET_MIN || req->bRequest == GET_MAX || req->bRequest == GET_RES)) {
      uint32_t hz = req->bRequest == GET_RES ? 0U : AUDIO_RATE_HZ;
      state.control[0] = (uint8_t)hz;
      state.control[1] = (uint8_t)(hz >> 8);
      state.control[2] = (uint8_t)(hz >> 16);
      return (uint8_t)USBD_CtlSendData(dev, state.control, 3U);
    }
    if (req->bmRequest == 0x22U && req->bRequest == SET_CUR) {
      state.pending = 2U;
      state.saved_request = *req;
      return (uint8_t)USBD_CtlPrepareRx(dev, state.control, 3U);
    }
  }
  return fail(dev, req);
}

static uint8_t control_received(USBD_HandleTypeDef *dev)
{
  uint8_t command = state.pending;
  state.pending = 0U;
  if (command == 1U) {
    if (state.control[0] > 1U) return fail(dev, &state.saved_request);
    state.mute = state.control[0];
    usb_audio_diag.muted = state.mute;
  } else if (command == 2U) {
    uint32_t hz = state.control[0] | ((uint32_t)state.control[1] << 8)
                   | ((uint32_t)state.control[2] << 16);
    if (hz != AUDIO_RATE_HZ) return fail(dev, &state.saved_request);
  }
  return USBD_OK;
}

static uint8_t data_in(USBD_HandleTypeDef *dev, uint8_t ep)
{
  if (ep == EP_NUMBER && state.busy) {
    state.busy = 0U;
    usb_audio_diag.packets_sent++;
    usb_audio_diag.bytes_sent += state.submitted_bytes;
    /* The next packet is queued only after this one has completed, so the
     * buffer is never overwritten while it is being sent.
     */
    queue_packet(dev);
  }
  return USBD_OK;
}
static uint8_t sof(USBD_HandleTypeDef *dev)
{
  usb_audio_diag.sof_count++;
  if (state.busy && usb_audio_diag.sof_count - state.submitted_sof > 4U) {
    /* Recover if the host stops polling without closing the stream. This
     * leaves a gap in the audio, so it is counted.
     */
    usb_audio_diag.recoveries++;
    close_stream(dev);
    if (state.alt == 1U && !state.suspended) (void)open_stream(dev);
  }
  queue_packet(dev);
  return USBD_OK;
}
static uint8_t incomplete(USBD_HandleTypeDef *dev, uint8_t ep)
{
  if (ep == EP_NUMBER && state.opened) {
    usb_audio_diag.incomplete_packets++;
    /* HAL has already aborted/disabled the incomplete IN transaction. */
    (void)USBD_LL_FlushEP(dev, PDM_AUDIO_EP);
    state.busy = 0U;
    /* The next SOF starts a new transfer instead of retrying the missed frame. */
  }
  return USBD_OK;
}

void PDM_AUDIO_Suspend(USBD_HandleTypeDef *dev)
{
  state.suspended = 1U;
  close_stream(dev);
}
void PDM_AUDIO_Resume(USBD_HandleTypeDef *dev)
{
  state.suspended = 0U;
  if (state.alt == 1U && dev->dev_state == USBD_STATE_CONFIGURED)
    (void)open_stream(dev);
}
static uint8_t *get_configuration(uint16_t *length)
{ *length = sizeof configuration; return configuration; }

/* Full-speed only, so no device qualifier descriptor is provided. */
USBD_ClassTypeDef USBD_PDM_AUDIO = {
  .Init = init, .DeInit = deinit, .Setup = setup,
  .EP0_TxSent = NULL, .EP0_RxReady = control_received,
  .DataIn = data_in, .DataOut = NULL, .SOF = sof,
  .IsoINIncomplete = incomplete, .IsoOUTIncomplete = NULL,
  .GetHSConfigDescriptor = get_configuration,
  .GetFSConfigDescriptor = get_configuration,
  .GetOtherSpeedConfigDescriptor = get_configuration,
  .GetDeviceQualifierDescriptor = NULL
};
