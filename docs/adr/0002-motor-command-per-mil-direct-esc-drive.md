| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-15 |

# ADR-0002: Motor command as a per-mil control action with a 1 ms offset, direct ESC drive

**Status**: Accepted
**Date**: 2026-09-11 (code since 2026-09-10, commit 8b6c8b3; `.ioc` saved 2026-09-14, a5eb60f)
**Deciders**: André Carmona Hernandes (mapping), Guilherme Villela (kept as is)

## Context

The two motor boards are ESCs: they read servo-style pulses of 1–2 ms at
100 Hz and ignore constant levels, so "zero duty" is *no signal*, not a stopped
motor (bench, 2026-09-08/09). The boards were first driven through an
optocoupler that inverted the signal and shortened the pulse by ~0.1 ms; with
it, 1.0 ms did not arm the ESC and 1.1 ms did. On 2026-09-10 the optocoupler
was removed and the TIM1 complementary outputs drive the ESC signal pins
directly (issue #16 tracks making the optocoupler work again, if ever).
Control code should not know the ESC protocol.

## Decision

- Every motor command in the firmware is a **control action in per mil of
  the ESC window, 0..1000**, never raw microseconds.
- `Motor_SetDutyCycle(right, left)` in `Core/Src/main.c` adds **1000 µs** and
  writes the TIM1 compare registers. TIM1 runs at 1 µs per step (PSC 79,
  ARR 9999, 100 Hz), so the pulse is `1000 + action` µs: 0 → 1.0 ms (ESC
  minimum), 1000 → 2.0 ms (ESC maximum).
- TIM1 CH1N (PA7, right motor) and CH2N (PB0, left motor) use
  `OCNPolarity` **HIGH** and `OCNIdleState` **RESET**: no optocoupler, no
  inversion.
- Experiments stay inside `MIN_CONTROL_ACTION` 50 .. `MAX_CONTROL_ACTION` 950
  (5–95 %). Action 0 (1.0 ms) is "armed, motor stopped": the firmware boots with
  both motors at 0 before enabling the outputs. ESC calibration (archived
  firmware) writes the actions 1000 then 0 directly.

## Alternatives considered

- **Raw microseconds everywhere (1100..2000)** — the mapping in force on
  2026-09-08/09; leaks the ESC protocol into every experiment and controller.
- **Plain duty cycle 0..ARR** — the original assumption; wrong for ESCs.
- **Keep the optocoupler with polarity LOW** — dropped with the hardware on
  2026-09-10; reopening it is issue #16 and would supersede this ADR.

## Consequences

- Controllers and experiments are written in 0..1000 and are independent of
  the ESC; a different actuator changes only `Motor_SetDutyCycle`.
- The clamp in `Motor_SetDutyCycle` bounds the compare register (0..ARR+1)
  *before* the offset, so actions above 1000 land past the 2 ms end of the
  window. Known; kept as is on 2026-09-11.
- The polarity (HIGH / idle RESET) and the 56-cycle ADC sampling are saved
  in the `.ioc` since 2026-09-14; a CubeMX regeneration reproduces them.
- Guarded: `Motor_SetDutyCycle`, `MAX_CONTROL_ACTION`, `MIN_CONTROL_ACTION`,
  the `OCNPolarity`/`OCNIdleState` lines of `MX_TIM1_Init`, the `TIM1.`
  section of `educational_aerial_bench.ioc`.

## Related

Issue #16. Runbooks `esc-calibration.md`, `motor-acquisition-sequence.md`.
`docs/architecture/README.md`, "Motor command mapping".
