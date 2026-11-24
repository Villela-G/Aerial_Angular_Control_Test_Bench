/**
 * @file    bench_uart.h
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Console on USART2: blocking prompts for the setup, DMA lines for the loop.
 * @version 0.1
 * @date    2026-09-29
 *
 * @copyright Copyright (c) 2026
 */

#ifndef BENCH_UART_H
#define BENCH_UART_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

/* Setup side (blocking, before the loop). */
void uartPrint(const char *text);
void uartPrintLine(const char *text);
bool uartReadChar(uint8_t *out_char, uint32_t timeout_ms);
uint8_t uartWaitChar(void);
uint8_t uartPromptChar(const char *prompt, const char *valid_options);
bool uartKeyPressed(void);
void uartFlushInput(void);

/* Loop side (DMA, never waits; a line while one is in flight is dropped). */
void uartSendDma(const char *text, uint16_t len);
void uartStopLine(void);

#endif /* BENCH_UART_H */
