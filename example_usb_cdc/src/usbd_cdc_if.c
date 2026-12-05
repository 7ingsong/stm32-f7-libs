/**
  ******************************************************************************
  * @file    usbd_cdc_if.c
  * @brief   CDC ACM (virtual COM port) class interface, CubeMX-style.
  *          Based on STM32_USB_Device_Library/Class/CDC/Src/usbd_cdc_if_template.c
  *
  *          The OTG_FS core is used without DMA (dma_enable = 0 in usbd_conf.c): the CPU moves
  *          every packet between the FIFO and the buffers below, so no D-cache maintenance is
  *          needed. Only when the USB core accesses RAM by itself (OTG_HS with DMA) buffers
  *          must be cache-maintained or non-cacheable.
  *
  *          Data flow:
  *            host -> USB interrupt -> CDC_Receive_FS() -> RX byte queue -> CDC_Read_FS() -> application
  *            application -> CDC_Send_FS() -> TX byte queue -> CDC_TxFlush_FS() -> USB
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
#include <string.h>

/* Private defines -----------------------------------------------------------*/
#define CDC_RX_RING_MASK   (CDC_RX_RING_SIZE - 1U)
#define CDC_TX_RING_MASK   (CDC_TX_RING_SIZE - 1U)

/* Private variables ---------------------------------------------------------*/
static USBD_CDC_LineCodingTypeDef linecoding =
{
  115200, /* baud rate (the host sets it with SET_LINE_CODING; USB ignores it) */
  0x00,   /* stop bits - 1 */
  0x00,   /* parity - none */
  0x08    /* nb. of bits - 8 */
};

/* Packet buffers handed to the class driver (one packet each) */
static uint8_t UserRxBufferFS[CDC_OUT_DATA_SIZE];
static uint8_t UserTxBufferFS[CDC_IN_DATA_SIZE];

/* Byte queues between the USB interrupt and the application.
 * RX: produced by the interrupt (CDC_Receive_FS), consumed by the application (CDC_Read_FS).
 * TX: produced by the application (CDC_Send_FS), consumed by CDC_TxFlush_FS().
 * Single producer / single consumer, indices are free-running and masked. */
static uint8_t RxRing[CDC_RX_RING_SIZE];
static volatile uint32_t RxHead;
static volatile uint32_t RxTail;
static uint8_t TxRing[CDC_TX_RING_SIZE];
static volatile uint32_t TxHead;
static volatile uint32_t TxTail;

volatile uint32_t CDC_RxBytes;
volatile uint32_t CDC_TxBytes;
volatile uint32_t CDC_RxOverruns;
volatile uint8_t  CDC_DTR;                /* set by the host with SET_CONTROL_LINE_STATE (port opened) */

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
      /* No data stage: the class passes the setup packet itself, DTR / RTS are the bits of wValue */
      CDC_DTR = (pbuf[2] & 0x01U) ? 1U : 0U;     /* DTR: raised by terminal programs when they open the port */
      break;

    case CDC_SEND_BREAK:
      break;

    default:
      break;
  }

  return USBD_OK;
}

/**
  * @brief  Packet received from the host (USB OUT endpoint). Called from the USB interrupt:
  *         copy the bytes into the RX queue and re-arm the endpoint.
  * @param  Buf: Buffer of data to be received
  * @param  Len: Number of data received (in bytes)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t CDC_Receive_FS(uint8_t *Buf, uint32_t *Len)
{
  uint32_t i;
  uint32_t n = *Len;

  CDC_RxBytes += n;

  for (i = 0U; i < n; i++)
  {
    uint32_t next = (RxHead + 1U) & CDC_RX_RING_MASK;

    if (next == RxTail)          /* queue full: drop the rest of the packet */
    {
      CDC_RxOverruns++;
      break;
    }
    RxRing[RxHead] = Buf[i];
    RxHead = next;
  }

  /* Prepare the next reception */
  (void)USBD_CDC_SetRxBuffer(&hUsbDeviceFS, &UserRxBufferFS[0]);
  (void)USBD_CDC_ReceivePacket(&hUsbDeviceFS);

  return USBD_OK;
}

/**
  * @brief  Packet transmitted to the host (IN endpoint transfer complete). USB interrupt.
  * @param  Buf: Buffer of data transmitted
  * @param  Len: Number of data transmitted (in bytes)
  * @param  epnum: Endpoint number
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t CDC_TransmitCplt_FS(uint8_t *Buf, uint32_t *Len, uint8_t epnum)
{
  (void)Buf;
  (void)Len;
  (void)epnum;
  /* TxState is cleared by the class driver before this callback; the main loop's next
   * CDC_TxFlush_FS() sends the next queued packet */
  return USBD_OK;
}

/* Application interface -----------------------------------------------------*/
/**
  * @brief  Take received bytes out of the RX queue (main loop).
  * @param  Buf: destination
  * @param  Len: space in Buf
  * @retval number of bytes copied (0 when nothing is pending)
  */
int32_t CDC_Read_FS(uint8_t *Buf, uint16_t Len)
{
  uint32_t n = 0U;

  while ((n < Len) && (RxTail != RxHead))
  {
    Buf[n] = RxRing[RxTail];
    n++;
    RxTail = (RxTail + 1U) & CDC_RX_RING_MASK;
  }

  return (int32_t)n;
}

/**
  * @brief  Queue bytes for the host (main loop). They are sent in 64-byte packets by
  *         CDC_TxFlush_FS(); a packet is still being transmitted when it is called.
  * @param  Buf: data
  * @param  Len: number of bytes
  * @retval 0 on success, -1 when the TX queue cannot take all the bytes (nothing is queued)
  */
int32_t CDC_Send_FS(const uint8_t *Buf, uint16_t Len)
{
  uint32_t i;

  if (Len > (CDC_TX_RING_SIZE - 1U))
  {
    return -1;
  }

  for (i = 0U; i < Len; i++)
  {
    if (((TxHead + 1U) & CDC_TX_RING_MASK) == TxTail)
    {
      return -1;             /* full: do not queue partially */
    }
    TxRing[TxHead] = Buf[i];
    TxHead = (TxHead + 1U) & CDC_TX_RING_MASK;
  }

  return 0;
}

/**
  * @brief  Discard the bytes still queued for the host (e.g. when the port was closed).
  */
void CDC_TxClear_FS(void)
{
  uint32_t primask = __get_PRIMASK();

  __disable_irq();
  TxTail = TxHead;
  __set_PRIMASK(primask);
}

/**
  * @brief  Send the next queued packet if the previous one has completed (main loop).
  */
void CDC_TxFlush_FS(void)
{
  USBD_CDC_HandleTypeDef *hcdc;
  uint32_t primask;
  uint32_t n = 0U;

  primask = __get_PRIMASK();
  __disable_irq();
  hcdc = (USBD_CDC_HandleTypeDef *)(hUsbDeviceFS.pClassDataCmsit[hUsbDeviceFS.classId]);

  if ((hcdc != NULL) && (hcdc->TxState == 0U))
  {
    while ((n < CDC_IN_DATA_SIZE) && (TxTail != TxHead))
    {
      UserTxBufferFS[n] = TxRing[TxTail];
      n++;
      TxTail = (TxTail + 1U) & CDC_TX_RING_MASK;
    }

    if (n > 0U)
    {
      (void)USBD_CDC_SetTxBuffer(&hUsbDeviceFS, &UserTxBufferFS[0], (uint16_t)n);
      (void)USBD_CDC_TransmitPacket(&hUsbDeviceFS);   /* TxState = 1 until the packet is out */
      CDC_TxBytes += n;
    }
  }

  __set_PRIMASK(primask);
}
