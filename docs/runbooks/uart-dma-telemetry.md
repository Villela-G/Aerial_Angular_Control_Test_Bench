| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# Console telemetry from the loop by DMA

**Runs**: the same `AA,...`, counts and `P,...`/`V,...` lines as before, now
sent by DMA instead of blocking the 10 ms tick; a check that no line is lost.
**Firmware**: `feat/uart-dma-telemetry` (on top of `feat/pid-incremental`),
any `APP_MODE`. **Hardware**: NUCLEO-F401RE, ST-LINK VCP; motors only as the
chosen mode needs them.

## Purpose

Every console line printed inside the loop used `HAL_UART_Transmit`, which
polls until the last byte is out: 86.8 µs per character at 115200 baud, about
3 ms of the 10 ms tick for a 35-character PID line, 1.1 ms per tick in the
acquisition mode. The 5 ms timeout also truncated any line above ~57
characters in silence. Now `uartSendDma()` (`Core/Src/bench_uart.c`) copies the
line to a buffer and
starts a DMA transfer (USART2_TX, DMA1 Stream 6, channel 4); the tick pays only
the `sprintf`. One transfer at a time: a line requested while the previous one
is still going out is dropped and counted, never queued, so the tick never
waits on the console (ADR-0003). The setup prompts (menu, encoder calibration)
stay blocking, before the loop. At stop the console prints `stop,<dropped>`.
In the same spirit, the acquisition sequence no longer calls `HAL_Delay(100)`
inside the tick between two steps (it froze the loop and lost ten ticks); the
100 ms pause is now counted in ticks, the motor holds the previous action and
nothing is printed, with LD2 still toggling.

## Prerequisites

- `.ioc` with DMA1 Stream 6 on USART2_TX and its NVIC line (saved), and the
  matching code in `main.c` (`MX_DMA_Init`, `hdma_usart2_tx`),
  `stm32f4xx_hal_msp.c` (DMA init and link in `HAL_UART_MspInit`) and
  `stm32f4xx_it.c` (`DMA1_Stream6_IRQHandler`). `MX_DMA_Init()` runs right
  after `MX_GPIO_Init()`, before `MX_USART2_UART_Init()`.
- The console helpers live in `Core/Src/bench_uart.c` (setup prompts and the
  DMA line); the arm encoder in `Core/Src/arm_encoder.c` (ADR-0008).
- Terminal on the VCP, 115200 8N1, logging to a file.

## Steps

1. Build and flash with `APP_MODE 0` (acquisition). Run the sequence as in
   `motor-acquisition-sequence.md`. The `AA,...` lines must be complete,
   38 characters each, one per tick with consecutive ticks (pauses
   included), and `stop,0` at the end. LD2 keeps toggling through the
   100 ms pause between steps (it used to freeze).
2. Build and flash with `APP_MODE 2` (PID). Run as in `pid-controller.md`.
   The `P,...`/`V,...`/`A,...` lines must be complete, one per tick (10 ms),
   with consecutive tick numbers: 41 characters are 3.6 ms of UART, 36 % of
   the 115200 baud link, so there is room for one line per tick and nothing
   more without a queue.
3. Press **B1** to stop. The console prints `stop,<dropped>`. Expect `stop,0`.
4. Regression on the tick: with a scope or logic analyser on LD2 (PA5), the
   toggle period must stay 10 ms with no jitter at the telemetry ticks; before
   this change the tick that printed was ~3 ms late to start the next work.
   Without instruments, compare a log with a previous blocking run: same line
   count for the same duration.

## Expected result

Same log format as before, no truncated or missing lines, `stop,0` at the
end. In a CubeMX regeneration the DMA block reappears identical (diff empty
outside the user sections).

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| No console output in the loop, setup prompts fine | `MX_DMA_Init()` missing or after `MX_USART2_UART_Init()`, or `DMA1_Stream6_IRQHandler` absent: the first transfer never completes and every next line is dropped | Check the init order in `main()` and the handler in `stm32f4xx_it.c` |
| `stop,<n>` with n > 0 | A line was requested while the previous transfer was in flight: line longer than the tick, or DMA stuck | Keep lines under ~100 characters at 10 ms; check the DMA IRQ |
| `stop,1` and a tick gap 0 → 2 right at the start | `flag_control` left set by the TIM2 during the setup: tick 0 ran at once and tick 1 found its line still going out (#62) | Firmware with the flags cleared before `while(1)` |
| First line garbled after a blocking prompt | Blocking transmit still in progress when the loop started | The setup ends with a blocking call that returns only when the byte is out; if a prompt was added inside the loop, remove it |
| Build error `hdma_usart2_tx` undeclared | Regeneration dropped the DMA (the `.ioc` lost the `Dma.*` lines) | Re-add DMA1 Stream 6 to USART2_TX in CubeMX and regenerate |
