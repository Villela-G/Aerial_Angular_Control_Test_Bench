| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-11-09 |

# Firmware architecture (V1)

This page describes the firmware on `develop` at release `v1.0`. Open
architecture questions live next to it: [execution-model.md](execution-model.md)
(bare metal vs RTOS) and [host-interface.md](host-interface.md) (serial menu vs
message protocol). Structural decisions are recorded in [docs/adr](../adr/README.md).

## Modules

`Core/Src/main.c` keeps the loop, the mode ticks and the temporary menu in its
`USER CODE` sections; CubeMX generates the rest from
`educational_aerial_bench.ioc`. The rest lives in modules we own:

| Module | Role |
|---|---|
| `bench_uart.c/.h` | Console on USART2: blocking prompts during the setup, one line per tick by DMA in the loop (`uartSendDma`), `stop,<dropped>` at the end |
| `arm_encoder.c/.h` | Arm angle from TIM5: nominal scale, zero and stops from the ±45° calibration (ADR-0011, which supersedes ADR-0006) |
| `controller.h`, `ctrl_pid.c/.h` | HAL-free arm angle controllers behind one interface (ADR-0008): positional, incremental and course-structure PID; the `PID_*` constants |
| `motor_hall.c/.h` | Cumulative counts of the two motor Hall encoders (TIM3 left, TIM4 right) |

## Build mode and menu

The **build** is chosen at compile time with `APP_MODE` (override with
`-DAPP_MODE=<n>`). Inside a build, the temporary serial menu (`MENU_TEMP`,
ADR-0003) picks the run; it also selects the PID form (ADR-0005), so it ships
in V1 and is deleted before V2.

| `APP_MODE` | Name | Menu | What the tick does |
|---|---|---|---|
| 0 | `APP_ACQUISITION` (default) | `0` right motor, `1` left motor, `2` ESC | `acquisitionTick()`: the chosen motor steps through 21 actions (per mil), 210 ticks each, the other stays at 0; action, raw ADC and both Hall counts streamed as `AA` every tick |
| 1 | `APP_ENCODER_GT` | `0` continue, `1` ESC | `encoderGroundTruthTick()`: right motor holds action 150, arm encoder (TIM5) counts streamed one per tick |
| 2 | `APP_PID_CONTROL` | `0` positional (P), `1` incremental (V), `2` course structure (A), `3` ESC | `pidControlTick()`: arm angle PID, motors driven differentially, one telemetry line per tick |

ESC calibration returns to the menu; any other option leaves it.

```mermaid
---
config:
  layout: elk
---
flowchart TB
  boot["Reset: encoders started, both motors at action 0,<br>TIM1 N outputs enabled, ADC1 armed, TIM2 at 100 Hz"] --> blink["LD2 blinks 1 s, 'Pronta. Botao abre menu.'"]
  blink --> menu["B1: menu"]
  menu -->|ESC| esc["ESC calibration"]
  esc --> menu
  menu -->|run chosen| arm["Outputs at action 0, B1: ESCs powered and armed"]
  arm -->|APP_ACQUISITION| acq["HA header, Hall counts zeroed"]
  arm -->|APP_ENCODER_GT| zero["Zero TIM5, B1, 2 s"]
  arm -->|APP_PID_CONTROL| cal["Encoder calibration at -45 and +45,<br>B1, controller reset, H header"]
  acq --> loop["while(1): on flag_control, wait flag_adc,<br>toggle LD2, run the mode tick"]
  zero --> loop
  cal --> loop
```

## Timing

- **TIM2** update interrupt every 10 ms (PSC 79, ARR 9999 at 80 MHz) sets
  `flag_control`; its TRGO triggers **one** ADC1 conversion (PC5/IN15,
  56-cycle sampling), whose end-of-conversion interrupt stores `g_adc_raw` and
  sets `flag_adc`. Interrupts only set flags; all work runs in the loop
  (ADR-0003).
- Both flags are cleared just before the loop, so tick 0 starts on a fresh
  TIM2 edge (#63).
- The loop waits for `flag_control`, then for `flag_adc`, toggles LD2 and runs
  the mode tick. Lines from the loop go out by DMA (`uartSendDma`): the tick
  pays only the `sprintf`, and a line of ~41 characters takes 3.6 ms of the
  10 ms tick at 115200 8N1. Setup prompts and headers stay blocking.
- **B1** (PC13, EXTI) sets `flag_button`, consumed by `wait_user()` in the
  setup and as the stop request in the loop.

## Motor command mapping (ADR-0002)

Every motor command is a **control action in per mil, 0..1000**.
`Motor_SetDutyCycle(right, left)` adds 1000 µs and writes TIM1 CCR1 (PA7,
CH1N, right) and CCR2 (PB0, CH2N, left); TIM1 runs at 1 µs per step, so the
pulse is `1000 + action` µs: 0 → 1 ms (ESC minimum), 1000 → 2 ms (ESC maximum).
The complementary outputs drive the ESC signal pins directly, polarity HIGH,
idle RESET, all saved in the `.ioc` since 2026-09-14 (no optocoupler).
Constant levels are not pulses: an ESC with the outputs disabled sees no
signal, which is *not* a stopped motor.

The PID drives the motors **differentially** around `PID_BASE_ACTION`: right
= base + u, left = base − u, each clamped to `[PID_IDLE_ACTION,
PID_MAX_ACTION]`, so neither motor stops while the controller runs.

## Sensors

| Sensor | Peripheral | Reading |
|---|---|---|
| Arm angle | TIM5 encoder, TI12 x4, internal pull-ups, input filter 5; nominal scale 4800 counts per arm turn (1600 × 3:1 pulley), zero and stops from the ±45° calibration (ADR-0011) | `arm_encoder.c`: `armAngleDeg()`, `countsToDeg()` |
| Motor speed | TIM4 (right), TIM3 (left) in encoder mode, 2 × DRV5011 in quadrature per motor; sides checked by hand (`motor-acquisition-sequence.md`) | `motor_hall.c`: cumulative counts, `int16_t` difference per tick; 28 counts per revolution (285 in 10 turns, 2026-10-27). Right board fixed on 2026-11-09 (#71) |
| Load cell | ADC1 IN15 via TIM2 TRGO | `g_adc_raw`, 0..4095 raw, one sample per tick; no conversion to force in the firmware |

## Console formats (ADR-0009)

| Mode | Line | Fields |
|---|---|---|
| `APP_ACQUISITION` | `HA,<R\|L>` | driven motor, once before the sequence |
| `APP_ACQUISITION` | `AA,%5lu,%2lu,%3d,%4lu,%7ld,%7ld` | tick, step, action (per mil), raw ADC, Hall counts right and left |
| `APP_ENCODER_GT` | `%8ld` | arm encoder counts |
| `APP_PID_CONTROL` | `H,<form>,Kp,Ki,Kd,Ts,dpc,base,max,setpoint` | run header: gains ×1000, Ts in ms, degrees per count ×10000, actions in per mil, setpoint in tenths of a degree |
| `APP_PID_CONTROL` | `<P\|V\|A>,tick,angle,error,P,I,D,u` | angle and error in tenths of a degree; P, I, D the terms (positional) or the components of du ×100 (other forms); u in action units |
| acquisition, PID | `stop,<dropped>` | end of the run, with the count of lines the DMA could not send |

## Safety

- Both actions are written to 0 before the TIM1 outputs are enabled at boot,
  and again after the menu; ESCs powered afterwards arm with the motors stopped.
- The PID stop sets both actions to 0 and disables the TIM1 outputs; the
  acquisition stop sets both actions to 0 with the ESCs still armed.
- `Error_Handler` and `HardFault_Handler` clear TIM1 `BDTR.MOE` before spinning.

## Known limits of V1

- **Thrust and RPM curves of the left motor only.** The right motor Hall
  board shorted the Nucleo 3.3 V until it was fixed on 2026-11-09 (#71); the
  right motor curve is not measured yet. PID runs that day show the right
  motor 13 to 17 % slower than the left one at the same action.
- The controller architecture asked in the review of #29 (how the differential
  control is structured) comes in a later PR; V1 keeps the mixing above.
- The serial menu is temporary (`TEMP(menu)`, deleted before V2).
- The optocoupler path (#16) is V2; V1 drives the ESCs directly.

## Related

ADR-0002 to ADR-0011. Runbooks: `motor-acquisition-sequence.md`,
`pid-controller.md`, `encoder-ground-truth.md`, `esc-calibration.md`,
`telemetry-logging.md`, `uart-dma-telemetry.md`, `build-and-flash-cubeide.md`.
