/* SPDX-License-Identifier: MIT
 * USB link counters for debugging, also visible in Live Expressions. Only a
 * board reset clears them. Some stalls are normal, for example a full-speed
 * device rejecting a device qualifier request.
 * Author: Deokho Kim
 */
#ifndef USB_DIAGNOSTICS_H
#define USB_DIAGNOSTICS_H
#include "usbd_def.h"

typedef struct {
  uint32_t sequence;
  uint32_t ms;
  USBD_SetupReqTypedef request;
  uint32_t state_after;
  uint32_t ep0_after;
} UsbSetupTrace;

typedef struct {
  uint32_t boot_stage; /* 1=USBD_Init, 2=register, 3=start, 4=start succeeded */
  uint32_t irq_count;
  uint32_t resets;
  uint32_t sof_count; /* Hardware SOFs, including before configuration. */
  uint32_t suspends;
  uint32_t resumes;
  uint32_t setups;
  uint32_t device_requests;
  uint32_t config_requests;
  uint32_t config_requested_length;
  uint32_t set_configuration_requests;
  uint32_t ep0_in_completions;
  uint32_t ep0_out_completions;
  uint32_t config_in_completions;
  uint32_t ep0_tx_calls;
  uint32_t ep0_tx_errors;
  uint32_t last_ep0_tx_length;
  uint32_t stalls;
  uint32_t vbus_present;
  uint32_t device_state;
  uint32_t ep0_state;
  USBD_SetupReqTypedef last_setup;
  UsbSetupTrace setup_history[16]; /* Ring; highest sequence is newest. */
} UsbLinkDiagnostics;

extern volatile UsbLinkDiagnostics usb_link_diag;
/* Used from the main loop, not from an interrupt. */
void UsbDiagnostics_Print(void);
#endif
