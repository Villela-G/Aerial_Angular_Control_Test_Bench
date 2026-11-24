| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-11 |

# ADR-0004: Bare-metal HAL super-loop until V1; RTOS evaluation open

**Status**: Proposed
**Date**: 2026-09-11
**Deciders**: Guilherme Villela, André Carmona Hernandes

## Context

The firmware is a STM32CubeMX/HAL project with a timer-paced super-loop
(ADR-0003). V1 (characterization + control) needs a 100 Hz control loop,
UART telemetry and interactive procedures; V2 adds several controllers and a
HIL simulator; V3 packages the bench for students of VAA and VANT, who must be
able to read and modify it. Whether an RTOS (FreeRTOS/CMSIS-RTOS2 via CubeMX)
pays for itself is an open question that the owners want to study properly,
not decide in passing. The governance work of 2026-09-11 explicitly parks it.

## Decision

- Up to and including **V1**, the firmware stays **bare metal**: HAL, one
  super-loop paced by TIM2, interrupts only set flags.
- The evaluation for V2 is documented in `docs/architecture/execution-model.md`
  (criteria, measurements to take on the bench, candidate structures). A new
  ADR closes it; this one is then Accepted (stay bare metal) or Superseded.

## Alternatives considered

- **FreeRTOS now** — no measured need yet; would change every module and the
  student material before the material exists.
- **Never RTOS** — premature; the HIL simulator and multi-controller work of
  V2 may justify tasks and queues.

## Consequences

- V1 code is written so that the timed part and the interactive part are
  separable (ADR-0003), which is also the shape an RTOS port would need.
- Guarded: adding an RTOS to the `.ioc` (`Mcu.IP` FREERTOS, `FREERTOS.`
  section) or a scheduler to `Core/` requires the closing ADR.

## Related

ADR-0003. `docs/architecture/execution-model.md` (created in the
`docs(architecture)` PR).
