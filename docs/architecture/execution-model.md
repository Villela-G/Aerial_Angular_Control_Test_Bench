| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-15 |

# Execution model: bare metal vs RTOS

**Status**: open question, parked by ADR-0004 (bare metal until V1). A closing
ADR decides it for V2. Nothing here is decided.

## What runs today

One HAL super-loop paced by TIM2 at 100 Hz: interrupts only set flags
(`flag_control`, `flag_adc`, `flag_button`), the loop consumes them; the
interactive part (serial menu) runs once before the loop (ADR-0003). Console
I/O is blocking on USART2 and is kept to short integer lines inside the tick.

## Forces

| Force | Pulls towards |
|---|---|
| 100 Hz control loop with deterministic ADC sampling | either; today's flags work |
| Serial acquisition/telemetry should not disturb the tick | a thread or DMA + ring buffer |
| Students of VANT/VAA already handle complex systems; well-defined messages between tasks are a teaching asset | RTOS |
| Students of digital control need the leanest code that solves the course problem; today's code is "perfect as is" for them | bare metal |
| STM32F401RE: 512 KB flash, 96 KB RAM; little room for big libraries | bare metal, or a small RTOS footprint |
| RTOS task stacks are RAM the F401 does not have to spare | measure before deciding |
| Time must be measured with a hardware timer, not SysTick/`HAL_GetTick` seconds (used in some places today) | independent of the model; fix in V1 |
| HIL simulator and several controllers in V2 | RTOS or a disciplined scheduler |

## Options on the table

1. **Stay bare metal, add DMA UART and a ring buffer** for the serial path;
   a fixed-rate scheduler in the loop. Smallest footprint; students see every
   line. Serial "thread" is emulated by DMA + interrupt.
2. **FreeRTOS (CMSIS-RTOS2 via CubeMX)** with three tasks: control (100 Hz,
   highest priority), acquisition/telemetry (serial), console/command; queues
   with defined message types between them. Teaches messaging; costs RAM
   (measure stacks) and flash; changes the student material.
3. **Two build profiles**: the lean bare-metal firmware for the digital
   control course, and the RTOS firmware for VANT/VAA. Doubles maintenance
   unless the hardware layer is shared (the `bench_hw` split points that way).

## Measurements to take before the ADR

- Flash and RAM of the current firmware (`arm-none-eabi-size`) and with
  FreeRTOS added by CubeMX with the three tasks, minimal stacks.
- Worst-case time of one tick today (hardware timer, e.g. TIM5 free-running at
  1 µs) including the UART line; jitter of the ADC sample.
- Stack high-water marks of each task in option 2 (`uxTaskGetStackHighWaterMark`).
- Time to teach: how many lines a student must read to change the controller
  in each option.

## Related

ADR-0003, ADR-0004, [host-interface.md](host-interface.md), Carmona's
comments of 2026-09-11 (recorded in the governance plan).
