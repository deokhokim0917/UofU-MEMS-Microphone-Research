/* Native behavioral checks. These do not simulate USB electrical signaling,
 * Windows drivers, real DMA timing, or microphone hardware.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fake_board.h"
#include "audio_capture.h"
#include "usbd_pdm_audio.h"
#include "usbd_ctlreq.h"
#include "usbd_ioreq.h"

static DMA_HandleTypeDef dma[4];
DFSDM_Filter_HandleTypeDef hdfsdm1_filter0 = {&dma[0], 0};
DFSDM_Filter_HandleTypeDef hdfsdm1_filter1 = {&dma[1], 1};
DFSDM_Filter_HandleTypeDef hdfsdm1_filter2 = {&dma[2], 2};
DFSDM_Filter_HandleTypeDef hdfsdm1_filter3 = {&dma[3], 3};
static DFSDM_Filter_HandleTypeDef *filter[4] = {
  &hdfsdm1_filter0, &hdfsdm1_filter1, &hdfsdm1_filter2, &hdfsdm1_filter3
};
static uint8_t start_order[4], starts, half, endpoint_open, transfer_pending;
static uint8_t *control_rx;
static uint8_t control_tx[8], last_packet[AUDIO_MAX_PACKET_BYTES];
static uint16_t control_length;
static unsigned stalls;
static uint64_t transmitted_frames;
static USBD_HandleTypeDef device;

HAL_StatusTypeDef HAL_DFSDM_FilterRegularStart_DMA(DFSDM_Filter_HandleTypeDef *f,
                                                int32_t *p, uint32_t count)
{
  assert(p == audio_dma[f->id] && count == AUDIO_DMA_FRAMES);
  start_order[starts++] = f->id;
  return HAL_OK;
}
HAL_StatusTypeDef HAL_DFSDM_FilterRegularStop_DMA(DFSDM_Filter_HandleTypeDef *f)
{ (void)f; return HAL_OK; }
USBD_StatusTypeDef USBD_LL_OpenEP(USBD_HandleTypeDef *d, uint8_t e, uint8_t t, uint16_t n)
{
  (void)d;
  assert(e == 0x81 && t == USBD_EP_TYPE_ISOC && n == 392);
  endpoint_open = 1;
  return USBD_OK;
}
USBD_StatusTypeDef USBD_LL_CloseEP(USBD_HandleTypeDef *d, uint8_t e)
{ (void)d; assert(e == 0x81); endpoint_open = transfer_pending = 0; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_FlushEP(USBD_HandleTypeDef *d, uint8_t e)
{ (void)d; assert(e == 0x81); transfer_pending = 0; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_Transmit(USBD_HandleTypeDef *d, uint8_t e, uint8_t *b, uint32_t n)
{
  (void)d;
  assert(endpoint_open && e == 0x81 && !transfer_pending);
  assert(n >= 376 && n <= 392 && n % 8 == 0);
  memcpy(last_packet, b, n);
  transmitted_frames += n/8;
  transfer_pending = 1;
  return USBD_OK;
}
void USBD_CtlError(USBD_HandleTypeDef *d, USBD_SetupReqTypedef *r)
{ (void)d; (void)r; stalls++; }
USBD_StatusTypeDef USBD_CtlSendData(USBD_HandleTypeDef *d, uint8_t *b, uint32_t n)
{ (void)d; assert(n <= sizeof control_tx); memcpy(control_tx,b,n); control_length=n; return USBD_OK; }
USBD_StatusTypeDef USBD_CtlPrepareRx(USBD_HandleTypeDef *d, uint8_t *b, uint32_t n)
{ (void)d; control_rx=b; control_length=n; return USBD_OK; }

static uint8_t request(uint8_t type, uint8_t code, uint16_t value, uint16_t index, uint16_t length)
{
  USBD_SetupReqTypedef r = {type,code,value,index,length};
  return USBD_PDM_AUDIO.Setup(&device, &r);
}
static void reset_test(void)
{
  memset(&device,0,sizeof device);
  memset((void *)&usb_audio_diag,0,sizeof usb_audio_diag);
  starts=half=endpoint_open=transfer_pending=0;
  transmitted_frames=0;
  assert(Audio_CaptureStart());
  assert(starts==4 && memcmp(start_order,(uint8_t[]){1,2,3,0},4)==0);
  device.dev_state=USBD_STATE_CONFIGURED;
  assert(USBD_PDM_AUDIO.Init(&device,1)==USBD_OK);
}
static void block(void)
{
  /* All microphones see distinct constant inputs; callback order is shuffled. */
  static const int32_t levels[4]={1000,-2000,3000,-4000};
  for (unsigned ch=0; ch<4; ++ch) {
    dma[ch].remaining=half ? AUDIO_DMA_FRAMES : AUDIO_BLOCK_FRAMES;
    for (unsigned i=0; i<AUDIO_BLOCK_FRAMES; ++i)
      audio_dma[ch][half*AUDIO_BLOCK_FRAMES+i]=levels[ch]*256+(int32_t)ch;
  }
  const unsigned order[4]={2,0,3,1};
  for (unsigned i=0; i<4; ++i) {
    if (half) HAL_DFSDM_FilterRegConvCpltCallback(filter[order[i]]);
    else HAL_DFSDM_FilterRegConvHalfCpltCallback(filter[order[i]]);
  }
  half^=1;
}
static int16_t pcm(const uint8_t *b) { return (int16_t)(b[0] | ((uint16_t)b[1]<<8)); }

static void check_descriptors(void)
{
  uint16_t n;
  uint8_t *d=USBD_PDM_AUDIO.GetFSConfigDescriptor(&n);
  assert(n==112 && (d[2] | d[3]<<8)==n && d[4]==2);
  unsigned p=0, interfaces=0, endpoints=0, ac_total=0;
  uint8_t current_if=0xFF, alt=0xFF;
  while (p<n) {
    assert(d[p]>=2 && p+d[p]<=n);
    if (d[p+1]==4) {
      current_if=d[p+2]; alt=d[p+3]; interfaces++;
      assert(d[p+5]==1);
      if (current_if==1) assert(d[p+4]==(alt==1 ? 1 : 0));
    }
    if (d[p+1]==0x24 && current_if==0) ac_total+=d[p];
    if (d[p+1]==0x24 && d[p+2]==2 && current_if==1) {
      assert(d[p]==11 && d[p+4]==4 && d[p+5]==2 && d[p+6]==16);
      assert((d[p+8]|d[p+9]<<8|d[p+10]<<16)==48000);
    }
    if (d[p+1]==5) {
      assert(current_if==1 && alt==1 && d[p+2]==0x81 && d[p+3]==5);
      assert((d[p+4]|d[p+5]<<8)==392 && d[p+6]==1); endpoints++;
    }
    p+=d[p];
  }
  assert(p==n && interfaces==3 && endpoints==1 && ac_total==42);
}

static void check_controls_and_streaming(void)
{
  reset_test();
  assert(request(0x81,USB_REQ_GET_INTERFACE,0,1,1)==USBD_OK && control_tx[0]==0);
  assert(request(0x01,USB_REQ_SET_INTERFACE,1,1,0)==USBD_OK && endpoint_open);
  for (int i=0;i<4;++i) block();
  USBD_PDM_AUDIO.SOF(&device);
  assert(pcm(last_packet)==250 && pcm(last_packet+2)==-500);
  assert(pcm(last_packet+4)==750 && pcm(last_packet+6)==-1000);
  assert(request(0xA2,0x81,0x0100,0x81,3)==USBD_OK);
  assert(control_length==3 && control_tx[0]==0x80 && control_tx[1]==0xBB);
  assert(request(0x22,0x01,0x0100,0x81,3)==USBD_OK);
  memcpy(control_rx,(uint8_t[]){0x80,0xBB,0},3);
  assert(USBD_PDM_AUDIO.EP0_RxReady(&device)==USBD_OK);
  assert(request(0x22,0x01,0x0100,0x81,3)==USBD_OK);
  memcpy(control_rx,(uint8_t[]){0x44,0xAC,0},3); /* 44100 Hz is rejected */
  assert(USBD_PDM_AUDIO.EP0_RxReady(&device)==USBD_FAIL);
  assert(request(0x21,0x01,0x0100,0x0200,1)==USBD_OK);
  control_rx[0]=1;
  assert(USBD_PDM_AUDIO.EP0_RxReady(&device)==USBD_OK);
  assert(request(0xA1,0x81,0x0100,0x0200,1)==USBD_OK && control_tx[0]==1);
  transfer_pending=0;
  USBD_PDM_AUDIO.DataIn(&device,1);
  for (unsigned i=0;i<usb_audio_diag.last_packet_bytes;++i) assert(last_packet[i]==0);
  assert(request(0x01,USB_REQ_SET_INTERFACE,2,1,0)==USBD_FAIL);
  assert(request(0x01,USB_REQ_SET_INTERFACE,1,0,0)==USBD_FAIL);
  assert(request(0x01,USB_REQ_SET_INTERFACE,0,1,0)==USBD_OK && !endpoint_open);
  assert(!audio_diag.streaming);
  assert(request(0x01,USB_REQ_SET_INTERFACE,1,1,0)==USBD_OK);
  PDM_AUDIO_Suspend(&device);
  assert(!endpoint_open && !audio_diag.streaming);
  PDM_AUDIO_Resume(&device);
  assert(endpoint_open && audio_diag.streaming);
  USBD_PDM_AUDIO.SOF(&device);
  USBD_PDM_AUDIO.IsoINIncomplete(&device,1);
  assert(usb_audio_diag.incomplete_packets==1);
  USBD_PDM_AUDIO.SOF(&device);
  assert(transfer_pending);
  for (unsigned i=0;i<6;++i) USBD_PDM_AUDIO.SOF(&device);
  assert(usb_audio_diag.recoveries>=1);
  USBD_PDM_AUDIO.DeInit(&device,1);
  assert(!endpoint_open && !audio_diag.streaming);
}

static void clock_drift_test(uint32_t ppm_ratio)
{
  reset_test();
  assert(request(0x01,USB_REQ_SET_INTERFACE,1,1,0)==USBD_OK);
  uint64_t blocks=0;
  for (uint32_t ms=1;ms<=60000;++ms) {
    uint64_t due=(uint64_t)ms*ppm_ratio/1000000U;
    while (blocks<due) { block(); blocks++; }
    if (transfer_pending) { transfer_pending=0; USBD_PDM_AUDIO.DataIn(&device,1); }
    USBD_PDM_AUDIO.SOF(&device);
  }
  assert(!audio_diag.capture_fault && !audio_diag.ring_overruns && !audio_diag.usb_underruns);
  assert(!usb_audio_diag.recoveries && !usb_audio_diag.transmit_errors);
  for (unsigned ch=0;ch<4;++ch) assert(audio_diag.dma_blocks[ch]==blocks);
  assert(audio_diag.ring_frames < 300);
  /* DC removal settles to near-zero for a constant input. */
  for (unsigned ch=0;ch<4;++ch) assert(audio_diag.pcm_peak[ch]<=1);
  printf("PASS 60 s simulated clock ratio %.5f, ring %u, frames queued %llu\n",
         ppm_ratio/1000000.0,audio_diag.ring_frames,(unsigned long long)transmitted_frames);
  USBD_PDM_AUDIO.DeInit(&device,1);
}

static void fault_tests(void)
{
  reset_test(); Audio_UsbBegin();
  for (unsigned i=0;i<100;++i) block();
  assert(audio_diag.ring_overruns>0 && audio_diag.ring_frames<=4096);
  uint8_t out[AUDIO_MAX_PACKET_BYTES];
  for (unsigned i=0;i<100;++i) Audio_MakeUsbPacket(out,0);
  assert(audio_diag.usb_underruns>0);
  reset_test();
  HAL_DFSDM_FilterRegConvHalfCpltCallback(filter[0]);
  HAL_DFSDM_FilterRegConvHalfCpltCallback(filter[0]);
  assert(audio_diag.capture_fault && audio_diag.sync_errors);
  reset_test();
  for (unsigned ch=0;ch<4;++ch) dma[ch].remaining=96; /* first half unsafe */
  for (unsigned ch=0;ch<4;++ch) HAL_DFSDM_FilterRegConvHalfCpltCallback(filter[ch]);
  assert(audio_diag.capture_fault && audio_diag.captured_frames==0);
}
int main(void)
{
  check_descriptors();
  check_controls_and_streaming();
  clock_drift_test(1000000); clock_drift_test(990000); clock_drift_test(1010000);
  fault_tests();
  puts("PASS descriptors, channel order, controls, mute, start/stop, suspend, recovery, fault detection");
  return 0;
}
