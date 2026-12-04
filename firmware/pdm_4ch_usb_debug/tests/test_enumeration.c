/* SPDX-License-Identifier: MIT
 * Host test of USB enumeration. Runs the real ST USB core, request
 * dispatcher, descriptors and audio class with the hardware layer mocked,
 * including EP0's 64-byte packet limit. This is not an electrical or
 * Windows test.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "usbd_core.h"
#include "usbd_desc.h"
#include "usbd_pdm_audio.h"
#include "fake_board.h"

uint32_t test_uid[3] = {0x12345678, 0x11223344, 0x55667788};
DFSDM_Filter_HandleTypeDef hdfsdm1_filter0, hdfsdm1_filter1;
DFSDM_Filter_HandleTypeDef hdfsdm1_filter2, hdfsdm1_filter3;
HAL_StatusTypeDef HAL_DFSDM_FilterRegularStart_DMA(DFSDM_Filter_HandleTypeDef *f,
                                                int32_t *p, uint32_t n)
{ (void)f; (void)p; (void)n; return HAL_OK; }
HAL_StatusTypeDef HAL_DFSDM_FilterRegularStop_DMA(DFSDM_Filter_HandleTypeDef *f)
{ (void)f; return HAL_OK; }

static USBD_HandleTypeDef dev;
static uint8_t *tx, *rx;
static uint32_t tx_len, rx_len, packets, iso_count;
static uint8_t pending, stall_in, stall_out, address;
static uint8_t response[512];
static uint32_t response_len;

USBD_StatusTypeDef USBD_LL_Init(USBD_HandleTypeDef *d) { (void)d; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_DeInit(USBD_HandleTypeDef *d) { (void)d; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_Start(USBD_HandleTypeDef *d) { (void)d; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_Stop(USBD_HandleTypeDef *d) { (void)d; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_OpenEP(USBD_HandleTypeDef *d,uint8_t e,uint8_t t,uint16_t n)
{ (void)d; assert((e&127)==0 ? (t==USBD_EP_TYPE_CTRL && n==64) : (e==0x81 && n==392)); return USBD_OK; }
USBD_StatusTypeDef USBD_LL_CloseEP(USBD_HandleTypeDef *d,uint8_t e)
{ (void)d; (void)e; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_FlushEP(USBD_HandleTypeDef *d,uint8_t e)
{ (void)d; (void)e; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_StallEP(USBD_HandleTypeDef *d,uint8_t e)
{ (void)d; if(e&128) stall_in=1; else stall_out=1; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_ClearStallEP(USBD_HandleTypeDef *d,uint8_t e)
{ (void)d; if(e&128) stall_in=0; else stall_out=0; return USBD_OK; }
uint8_t USBD_LL_IsStallEP(USBD_HandleTypeDef *d,uint8_t e)
{ (void)d; return (e&128) ? stall_in : stall_out; }
USBD_StatusTypeDef USBD_LL_SetUSBAddress(USBD_HandleTypeDef *d,uint8_t a)
{ (void)d; address=a; return USBD_OK; }
USBD_StatusTypeDef USBD_LL_Transmit(USBD_HandleTypeDef *d,uint8_t e,uint8_t *p,uint32_t n)
{
  (void)d;
  if ((e&127)==0) { tx=p; tx_len=n>64 ? 64 : n; pending=1; }
  else {
    assert(e==0x81 && n>=376 && n<=392 && n%8==0);
    if (usb_test_silence) for(uint32_t i=0;i<n;i++) assert(p[i]==0);
    iso_count++;
  }
  return USBD_OK;
}
USBD_StatusTypeDef USBD_LL_PrepareReceive(USBD_HandleTypeDef *d,uint8_t e,uint8_t *p,uint32_t n)
{ (void)d; assert(e==0); rx=p; rx_len=n; return USBD_OK; }
uint32_t USBD_LL_GetRxDataSize(USBD_HandleTypeDef *d,uint8_t e)
{ (void)d; (void)e; return rx_len; }
void USBD_LL_Delay(uint32_t ms) { (void)ms; }

static void setup(uint8_t type,uint8_t code,uint16_t value,uint16_t index,uint16_t length)
{
  uint8_t raw[8]={type,code,value,value>>8,index,index>>8,length,length>>8};
  /* A SETUP token clears the hardware EP0 stall condition. */
  stall_in=stall_out=pending=0; packets=response_len=0; tx=rx=NULL; tx_len=rx_len=0;
  (void)USBD_LL_SetupStage(&dev,raw);
}

static void read_control(void)
{
  while(dev.ep0_state==USBD_EP0_DATA_IN) {
    assert(pending && !stall_in && packets<10);
    assert(response_len+tx_len<=sizeof response);
    if(tx_len) memcpy(response+response_len,tx,tx_len);
    response_len+=tx_len; packets++; pending=0;
    (void)USBD_LL_DataInStage(&dev,0,NULL);
  }
  /* ST deliberately stalls further IN tokens when entering OUT status. */
  assert(dev.ep0_state==USBD_EP0_STATUS_OUT && rx_len==0);
  (void)USBD_LL_DataOutStage(&dev,0,NULL);
}

static void finish_write(void)
{
  assert(dev.ep0_state==USBD_EP0_STATUS_IN && pending && tx_len==0);
  pending=0;
  (void)USBD_LL_DataInStage(&dev,0,NULL);
}

int main(void)
{
  assert(USBD_Init(&dev,&FS_Desc,0)==USBD_OK);
  assert(USBD_RegisterClass(&dev,&USBD_PDM_AUDIO)==USBD_OK);
  assert(USBD_Start(&dev)==USBD_OK);
  USBD_LL_SetSpeed(&dev,USBD_SPEED_FULL);
  assert(USBD_LL_Reset(&dev)==USBD_OK);

  setup(0x80,6,0x0100,0,64); read_control();
  assert(response_len==18 && response[7]==64 && response[17]==1);
  USBD_LL_Reset(&dev); /* Typical host probe/reset/address sequence. */
  setup(0,5,7,0,0); finish_write();
  assert(address==7 && dev.dev_state==USBD_STATE_ADDRESSED);
  setup(0x80,6,0x0100,0,18); read_control();
  assert(response_len==18);
  setup(0x80,6,0x0200,0,9); read_control();
  unsigned total=response[2]|((unsigned)response[3]<<8);
  assert(response_len==9 && total==112);
  setup(0x80,6,0x0200,0,(uint16_t)total); read_control();
  uint16_t expected_len;
  const uint8_t *expected=USBD_PDM_AUDIO.GetFSConfigDescriptor(&expected_len);
  assert(response_len==112 && packets==2 && memcmp(response,expected,112)==0);
  /* A request longer than the descriptor ends with a short second packet. */
  setup(0x80,6,0x0200,0,255); read_control();
  assert(response_len==112 && packets==2);
  for(unsigned i=0;i<=5;i++) {
    setup(0x80,6,0x0300|i,i ? 0x0409 : 0,255); read_control();
    assert(response_len==response[0] && response[1]==3 && response_len%2==0);
  }
  setup(0x80,6,0x0600,0,10); assert(stall_in && stall_out); /* FS qualifier */
  setup(0,9,1,0,0); finish_write();
  assert(dev.dev_state==USBD_STATE_CONFIGURED && usb_audio_diag.configured);
  setup(0x81,10,0,1,1); read_control(); assert(response_len==1 && response[0]==0);
  setup(0xA2,0x81,0x0100,0x81,3); read_control();
  assert(response_len==3 && response[0]==0x80 && response[1]==0xBB);
  setup(0x22,1,0x0100,0x81,3);
  assert(rx_len==3 && rx && ((uintptr_t)rx%4)==0);
  memcpy(rx,(uint8_t[]){0x80,0xBB,0},3);
  USBD_LL_DataOutStage(&dev,0,rx); finish_write();
  setup(0x21,1,0x0100,0x0200,1);
  assert(rx_len==1 && rx); *rx=1;
  USBD_LL_DataOutStage(&dev,0,rx); finish_write();
  setup(0xA1,0x81,0x0100,0x0200,1); read_control(); assert(response[0]==1);
  /* An invalid frequency is stalled, not acknowledged. */
  setup(0x22,1,0x0100,0x81,3);
  memcpy(rx,(uint8_t[]){0x44,0xAC,0},3);
  USBD_LL_DataOutStage(&dev,0,rx); assert(stall_in && stall_out && !pending);

  usb_test_silence=1;
  setup(0x01,11,1,1,0); finish_write();
  assert(usb_audio_diag.alternate==1);
  USBD_LL_SOF(&dev); assert(iso_count==1);
  USBD_LL_DataInStage(&dev,1,NULL);
  assert(iso_count==2 && usb_audio_diag.packets_sent==1);
  setup(0x01,11,0,1,0); finish_write();
  assert(usb_audio_diag.alternate==0);
  USBD_LL_Reset(&dev);
  assert(!usb_audio_diag.configured);
  puts("PASS real ST core: descriptor 64+48 transfer, strings, address/configure,");
  puts("     interface, fixed rate, mute, rejected rate, silent ISO IN, bus reset.");
}
