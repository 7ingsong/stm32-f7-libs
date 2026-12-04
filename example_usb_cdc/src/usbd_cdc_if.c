/**
  ******************************************************************************
  * @file    usbd_cdc_if.c
  * @brief   CDC ACM (virtual COM port) class interface, CubeMX-style.
  *          Based on STM32_USB_Device_Library/Class/CDC/Src/usbd_cdc_if_template.c
  *
  *          The USB OTG core moves the packets itself between the endpoints and
  *          the buffers below, so with the Cortex-M7 D-cache enabled the buffers
  *          must be maintained (they are 32-byte aligned and own whole cache lines).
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

/* Includes ------------------------------------------------------------------*/
#include "usbd_cdc_if.h"
#include "usb_device.h"

/* Private defines -----------------------------------------------------------*/
#define CDC_RX_BUFFER_SIZE   ((CDC_OUT_DATA_SIZE + 31U) & ~31U)
#define CDC_TX_BUFFER_SIZE   ((CDC_IN_DATA_SIZE + 31U) & ~31U)

/* Private variables ---------------------------------------------------------*/
/* Buffer received from the host (written by the USB core) */
__attribute__((aligned(32))) static uint8_t UserRxBufferFS[CDC_RX_BUFFER_SIZE];
/* Buffer transmitted to the host (read by the USB core) */
__attribute__((aligned(32))) static uint8_t UserTxBufferFS[CDC_TX_BUFFER_SIZE];

static USBD_CDC_LineCodingTypeDef linecoding =
{
  115200, /* baud rate */
  0x00,   /* stop bits - 1 */
  0x00,   /* parity - none */
  0x08    /* nb. of bits - 8 */
};

/* Private function prototypes -----------------------------------------------*/
int8_t CDC_Init_FS(void);
int8_t CDC_DeInit_FS(void);
int8_t CDC_Control_FS(uint8_t cmd, uint8_t *pbuf, uint16_t length);
int8_t CDC_Receive_FS(uint8_t *Buf, uint32_t *Len);
int8_t CDC_TransmitCplt_FS(uint8_t *Buf, uint32_t *Len, uint8_t epnum);

USBD_CDC_ItfTypeDef USBD_Interface_fops_FS =
{
  CDC_Init_FS,
  CDC_DeInit_FS,
  CDC_Control_FS,
  CDC_Receive_FS,
  CDC_TransmitCplt_FS
};

/* Private functions ---------------------------------------------------------*/
int8_t CDC_Init_FS(void)
{
  /* Set the receive buffer (re-armed after every packet in CDC_Receive_FS) */
  (void)USBD_CDC_SetRxBuffer(&hUsbDeviceFS, &UserRxBufferFS[0]);
  return USBD_OK;
}

int8_t CDC_DeInit_FS(void)
{
  return USBD_OK;
}

/**
  * @brief  Manage the CDC class requests
  * @param  cmd: Command code
  * @param  pbuf: Buffer containing command data (request parameters)
  * @param  length: Number of data to be sent (for commands only)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t CDC_Control_FS(uint8_t cmd, uint8_t *pbuf, uint16_t length)
{
  (void)length;

  switch (cmd)
  {
    case CDC_SEND_ENCAPSULATED_COMMAND:
      break;

    case CDC_GET_ENCAPSULATED_RESPONSE:
      break;

    case CDC_SET_COMM_FEATURE:
      break;

    case CDC_GET_COMM_FEATURE:
      break;

    case CDC_CLEAR_COMM_FEATURE:
      break;

    case CDC_SET_LINE_CODING:
      linecoding.bitrate    = (uint32_t)(pbuf[0] | (pbuf[1] << 8) | (pbuf[2] << 16) | (pbuf[3] << 24));
      linecoding.format     = pbuf[4];
      linecoding.paritytype = pbuf[5];
      linecoding.datatype   = pbuf[6];
      break;

    case CDC_GET_LINE_CODING:
      pbuf[0] = (uint8_t)(linecoding.bitrate);
      pbuf[1] = (uint8_t)(linecoding.bitrate >> 8);
      pbuf[2] = (uint8_t)(linecoding.bitrate >> 16);
      pbuf[3] = (uint8_t)(linecoding.bitrate >> 24);
      pbuf[4] = linecoding.format;
      pbuf[5] = linecoding.paritytype;
      pbuf[6] = linecoding.datatype;
      break;

    case CDC_SET_CONTROL_LINE_STATE:
      break;

    case CDC_SEND_BREAK:
      break;

    default:
      break;
  }

  return USBD_OK;
}

/**
  * @brief  Data received over USB OUT endpoint are sent over CDC interface
  *         through this function. Called from the USB interrupt.
  * @param  Buf: Buffer of data to be received
  * @param  Len: Number of data received (in bytes)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t CDC_Receive_FS(uint8_t *Buf, uint32_t *Len)
{
  /* The USB core wrote the packet directly into RAM: drop the stale D-cache lines
   * before the CPU looks at them */
  SCB_InvalidateDCache_by_Addr((uint32_t *)UserRxBufferFS, (int32_t)CDC_RX_BUFFER_SIZE);

  /* Application hook (echo in this example) */
  (void)CDC_Receive_Callback(Buf, Len);

  /* Prepare the next reception */
  (void)USBD_CDC_SetRxBuffer(&hUsbDeviceFS, &UserRxBufferFS[0]);
  (void)USBD_CDC_ReceivePacket(&hUsbDeviceFS);

  return USBD_OK;
}

/**
  * @brief  Data transmitted callback (IN endpoint transfer complete). USB interrupt.
  * @param  Buf: Buffer of data to be received
  * @param  Len: Number of data received (in bytes)
  * @param  epnum: Endpoint number
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t CDC_TransmitCplt_FS(uint8_t *Buf, uint32_t *Len, uint8_t epnum)
{
  (void)CDC_TransmitCplt_Callback(Buf, Len, epnum);
  return USBD_OK;
}

/* Application interface -----------------------------------------------------*/
/**
  * @brief  Send a packet to the host ( CDC_IN_EP )
  * @param  Buf: Buffer of data to be sent
  * @param  Len: Number of data to be sent (in bytes), truncated to CDC_IN_DATA_SIZE
  * @retval USBD_OK if all operations are OK else USBD_FAIL or USBD_BUSY
  */
uint8_t CDC_Transmit_FS(uint8_t *Buf, uint16_t Len)
{
  USBD_CDC_HandleTypeDef *hcdc;
  uint32_t primask;

  if (Len > CDC_IN_DATA_SIZE)
  {
    Len = CDC_IN_DATA_SIZE;
  }

  /* TxState is cleared from the USB interrupt */
  primask = __get_PRIMASK();
  __disable_irq();
  hcdc = (USBD_CDC_HandleTypeDef *)(hUsbDeviceFS.pClassDataCmsit[hUsbDeviceFS.classId]);
  if ((hcdc == NULL) || (hcdc->TxState != 0U))
  {
    __set_PRIMASK(primask);
    return USBD_BUSY;
  }

  /* Copy so that the caller's buffer can be reused right away, and push the data
   * to RAM for the USB core (D-cache) */
  memcpy(UserTxBufferFS, Buf, Len);
  SCB_CleanDCache_by_Addr((uint32_t *)UserTxBufferFS, (int32_t)CDC_TX_BUFFER_SIZE);

  (void)USBD_CDC_SetTxBuffer(&hUsbDeviceFS, &UserTxBufferFS[0], Len);
  __set_PRIMASK(primask);

  return USBD_CDC_TransmitPacket(&hUsbDeviceFS);
}
