/* Test build still uses the real ST USB public types and request constants. */
#ifndef TEST_USBD_CONF_H
#define TEST_USBD_CONF_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define __PACKED __attribute__((packed))
#define __IO volatile
#define __STATIC_INLINE static inline
#define UNUSED(x) ((void)(x))
#define USBD_MAX_NUM_INTERFACES 2U
#define USBD_LPM_ENABLED 0U
#define USBD_SELF_POWERED 1U
#define USBD_MAX_STR_DESC_SIZ 512U
extern uint32_t test_uid[3];
#define UID_BASE ((uintptr_t)test_uid)
#endif
