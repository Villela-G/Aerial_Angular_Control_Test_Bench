/**
 * @file    bench_uart.c
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Console on USART2: blocking prompts for the setup, DMA lines for the loop (ADR-0003, ADR-0008).
 * @version 0.1
 * @date    2026-09-29
 *
 * @copyright Copyright (c) 2026
 */

#include "bench_uart.h"
#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef huart2;   /* main.c, CubeMX generated */

/* ---- Setup side: blocking, before while(1) only ------------------------ */
/* Blocking console prompts: setup (USER CODE 2) only, never in the loop. */
void uartPrint(const char *text)
{
  HAL_UART_Transmit(&huart2, (uint8_t *)text, (uint16_t)strlen(text), HAL_MAX_DELAY);
}

void uartPrintLine(const char *text)
{
  uartPrint(text);
  uartPrint("\r\n");
}

bool uartReadChar(uint8_t *out_char, uint32_t timeout_ms)
{
  if (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_ORE))
  {
    __HAL_UART_CLEAR_OREFLAG(&huart2);
  }
  return HAL_UART_Receive(&huart2, out_char, 1U, timeout_ms) == HAL_OK;
}

uint8_t uartWaitChar(void)
{
  uint8_t received = 0U;

  while (!uartReadChar(&received, HAL_MAX_DELAY))
  {
  }
  char echo[2] = {(char)received, '\0'};
  uartPrint(echo);
  return received;
}

uint8_t uartPromptChar(const char *prompt, const char *valid_options)
{
  for (;;)
  {
    uartPrint(prompt);
    uint8_t choice = uartWaitChar();
    uartPrint("\r\n");
    if (strchr(valid_options, (int)choice) != NULL)
    {
      return choice;
    }
    uartPrintLine("Opcao invalida.");
  }
}

bool uartKeyPressed(void)
{
  if (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_RXNE))
  {
    (void)huart2.Instance->DR; /* consume the byte, clears RXNE */
    return true;
  }
  if (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_ORE))
  {
    __HAL_UART_CLEAR_OREFLAG(&huart2);
    return true;
  }
  return false;
}

void uartFlushInput(void)
{
  while (uartKeyPressed())
  {
  }
}

/* ---- Loop side: DMA, never waits ---------------------------------------- */
/* Loop telemetry by DMA (USART2_TX on DMA1 Stream 6, channel 4). The tick
 * formats its line and uartSendDma() copies it to uartTxBuf and starts the
 * transfer: the CPU is back in a few microseconds instead of
 * ~87 us per character (115200 baud), and the line length no longer eats the
 * 10 ms tick. One transfer at a time: a line requested while the previous one
 * is still going out is dropped and counted in uartDropped, never queued, so
 * the tick never waits on the console (ADR-0003). At 41 characters a line
 * takes ~3.6 ms, so a drop means a line longer than the tick, or a stuck DMA.
 * Setup prompts (menu, calibration) stay blocking: they run before the loop. */
#define UART_TX_LEN 64U
static uint8_t uartTxBuf[UART_TX_LEN];
static uint32_t uartDropped = 0U;

/**
  * @brief  Send one console line from the loop by DMA, or drop it if the
  *         previous transfer is still in flight.
  * @param  text line to send (need not be null-terminated).
  * @param  len  bytes to send, clamped to UART_TX_LEN.
  */
void uartSendDma(const char *text, uint16_t len)
{
  if (len > UART_TX_LEN)
  {
    len = (uint16_t)UART_TX_LEN;
  }
  if (huart2.gState != HAL_UART_STATE_READY)
  {
    uartDropped++;
    return;
  }
  memcpy(uartTxBuf, text, len);
  if (HAL_UART_Transmit_DMA(&huart2, uartTxBuf, len) != HAL_OK)
  {
    uartDropped++;
  }
}

/**
  * @brief  Wait (bounded) for the DMA line in flight, then print the stop
  *         line blocking: "stop,<dropped>" with the count of lines the DMA
  *         path dropped during the run (0 expected). The loop no longer
  *         controls anything at this point, so blocking is fine.
  */
void uartStopLine(void)
{
  uint32_t t0 = HAL_GetTick();

  while ((huart2.gState != HAL_UART_STATE_READY) && ((HAL_GetTick() - t0) < 20U))
  {
  }
  char line[24];

  sprintf(line, "stop,%lu\r\n", (unsigned long)uartDropped);
  HAL_UART_Transmit(&huart2, (uint8_t *)line, (uint16_t)strlen(line), 10);
}
