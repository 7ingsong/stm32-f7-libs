/**
  ******************************************************************************
  * @file    usbd_cdc_if.h
  * @brief   Header for usbd_cdc_if.c: CDC ACM (virtual COM port) class interface.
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

#ifndef __USBD_CDC_IF_H
#define __USBD_CDC_IF_H
#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "usbd_cdc.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Endpoint and buffer sizes of the CDC interface (full speed).
 * CDC_DATA_FS_MAX_PACKET_SIZE / CDC_CMD_PACKET_SIZE come from usbd_cdc.h */
#ifndef CDC_IN_EP
#define CDC_IN_EP                                   0x81U  /* EP1 for data IN       */
#endif
#ifndef CDC_OUT_EP
#define CDC_OUT_EP                                  0x01U  /* EP1 for data OUT      */
#endif
#ifndef CDC_CMD_EP
#define CDC_CMD_EP                                  0x82U  /* EP2 for CDC commands  */
#endif

#define CDC_IN_DATA_SIZE                            64U    /* Max packet size of the IN endpoint  */
#define CDC_OUT_DATA_SIZE                           64U    /* Max packet size of the OUT endpoint */

/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
extern USBD_CDC_ItfTypeDef USBD_Interface_fops_FS;

int8_t  CDC_Init_FS(void);
int8_t  CDC_DeInit_FS(void);
int8_t  CDC_Control_FS(uint8_t cmd, uint8_t *pbuf, uint16_t length);
int8_t  CDC_Receive_FS(uint8_t *Buf, uint32_t *Len);
int8_t  CDC_TransmitCplt_FS(uint8_t *Buf, uint32_t *Len, uint8_t epnum);

/* Application interface: send data to the host (copied into the TX buffer,
 * returns USBD_BUSY while a previous packet is still being transmitted) and
 * the receive hook (called from the USB interrupt with the received data). */
uint8_t CDC_Transmit_FS(uint8_t *Buf, uint16_t Len);
int8_t  CDC_Receive_Callback(uint8_t *Buf, uint32_t *Len);
int8_t  CDC_TransmitCplt_Callback(uint8_t *Buf, uint32_t *Len, uint8_t epnum);

#ifdef __cplusplus
}
#endif

#endif /* __USBD_CDC_IF_H */
