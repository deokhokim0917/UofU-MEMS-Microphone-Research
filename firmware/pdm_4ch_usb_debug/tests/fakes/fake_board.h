/* Native test substitute for only the HAL operations audio_capture.c uses. */
#ifndef FAKE_BOARD_H
#define FAKE_BOARD_H
#include <stdint.h>
typedef struct { uint32_t remaining; } DMA_HandleTypeDef;
typedef struct { DMA_HandleTypeDef *hdmaReg; uint8_t id; } DFSDM_Filter_HandleTypeDef;
typedef enum { HAL_OK = 0, HAL_ERROR = 1 } HAL_StatusTypeDef;
#define __HAL_DMA_GET_COUNTER(h) ((h)->remaining)
#define __DMB() __asm__ volatile("" ::: "memory")
HAL_StatusTypeDef HAL_DFSDM_FilterRegularStart_DMA(DFSDM_Filter_HandleTypeDef *, int32_t *, uint32_t);
HAL_StatusTypeDef HAL_DFSDM_FilterRegularStop_DMA(DFSDM_Filter_HandleTypeDef *);
void HAL_DFSDM_FilterRegConvHalfCpltCallback(DFSDM_Filter_HandleTypeDef *);
void HAL_DFSDM_FilterRegConvCpltCallback(DFSDM_Filter_HandleTypeDef *);
#endif
