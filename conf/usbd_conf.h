/**
  ******************************************************************************
  * @file    usbd_conf.h
  * @brief   Default USB Device Library configuration. It is used to BUILD the
  *          STM32_USB_Device_Library static library and by projects that do not
  *          provide their own usbd_conf.h.
  *          Derived from STM32_USB_Device_Library/Core/Inc/usbd_conf_template.h
  *          (STM32 USB Device Library V2.11.7) with the values CubeMX generates
  *          for a simple device (no LPM / BOS / user string descriptors).
  *
  *          Projects that need other values put their own usbd_conf.h in e.g. inc/
  *          and point the library at it, so that the library and the application
  *          are built consistently:
  *
  *              set(STM32F7_USB_CONF_DIR ${CMAKE_CURRENT_SOURCE_DIR}/inc)
  *              add_subdirectory(libs)
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2015 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __USBD_CONF_H
#define __USBD_CONF_H
#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f7xx_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Common Config */
#define USBD_MAX_NUM_INTERFACES                     1U
#define USBD_MAX_NUM_CONFIGURATION                  1U
#define USBD_MAX_STR_DESC_SIZ                       0x100U
#define USBD_SELF_POWERED                           1U
#define USBD_DEBUG_LEVEL                            0U
/* #define USBD_USER_REGISTER_CALLBACK             1U */

/* Class specific settings have defaults in the class sources; see
   STM32_USB_Device_Library/Core/Inc/usbd_conf_template.h for the full list, e.g.
   USBD_SUPPORT_USER_STRING_DESC, USBD_CLASS_BOS_ENABLED (BillBoard, ECM, RNDIS, DFU),
   MSC_MEDIA_PACKET, USBD_CDC_INTERVAL, USBD_DFU_XFERS_IZE, USBD_AUDIO_FREQ, ... */

/* Exported macro ------------------------------------------------------------*/
/* Memory management macros: the library allocates class data and buffers with
   USBD_malloc - newlib heap via _sbrk (Startup/src/sysmem.c) */
#define USBD_malloc               malloc
#define USBD_free                 free
#define USBD_memset               memset
#define USBD_memcpy               memcpy
#define USBD_Delay                HAL_Delay

/* DEBUG macros - they must exist unconditionally (the class sources use them) */
#if (USBD_DEBUG_LEVEL > 0)
#define  USBD_UsrLog(...)   do { printf(__VA_ARGS__); printf("\n"); } while (0)
#else
#define  USBD_UsrLog(...)   do {} while (0)
#endif
#if (USBD_DEBUG_LEVEL > 1)
#define  USBD_ErrLog(...)   do { printf("ERROR: "); printf(__VA_ARGS__); printf("\n"); } while (0)
#else
#define  USBD_ErrLog(...)   do {} while (0)
#endif

/* Exported functions ------------------------------------------------------- */

#ifdef __cplusplus
}
#endif

#endif /* __USBD_CONF_H */
