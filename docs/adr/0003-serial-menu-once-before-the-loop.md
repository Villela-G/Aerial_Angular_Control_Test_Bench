| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-22 |

# ADR-0003: Interactive setup before `while(1)`, timed loop, application mode chosen at compile time

**Status**: Accepted
**Date**: 2026-09-07 (decision), recorded 2026-09-11, generalized 2026-09-15
**Deciders**: André Carmona Hernandes, Guilherme Villela

## Context

The bench is operated from a blocking UART console with no OS. Experiments are
long, interactive procedures (power the ESCs, press B1, wait) while the timed
part of the firmware (TIM2 tick at 100 Hz, ADC sample per tick) must not be
disturbed by console I/O. On 2026-09-07 a refactor moving the menu into a
module and into the loop was proposed and declined: the code stays in
`main.c`, in the style of its author. On 2026-09-15 the lean line without the
serial menu became `develop`: the application is selected at compile time and
the interactive part shrank to B1 handshakes.

## Decision

- The **application mode is chosen at compile time** (`APP_MODE` in `main.c`,
  `-DAPP_MODE=<n>` from the build): acquisition, encoder ground truth,
  controllers. There is no runtime menu on this line (the former serial menu is
  archived in `archive/feat-andre_from_bench_firmware`).
- Everything **interactive** (waiting for B1 with the ESCs armed, zeroing the
  arm encoder at the reference) runs **once**, in `USER CODE 2` of `main()`,
  before `while(1)`.
- The `while(1)` is the **timed** part only: paced by `flag_control` (TIM2
  update) and `flag_adc`, it toggles LD2 and calls the mode tick
  (`acquisitionTick()`, `encoderGroundTruthTick()`, ...). Console output inside
  the tick is kept to short integer lines (the UART is blocking; ~87 µs per
  character at 115200 baud). B1 inside the loop may only stop.
- To run another mode the firmware is rebuilt; to repeat a run the board is
  reset.

## Alternatives considered

- **Menu inside the loop / a mode state machine in the loop** — mixes blocking
  console I/O with the 10 ms tick; declined 2026-09-07.
- **Menu in its own module (`bench_control`)** — the compile-time modes in
  `bench_hw`/`bench_control`/`bench_characterization` exist but are not
  called; the owners chose to keep the menu in `main.c`.

## Consequences

- Adding an experiment = one `APP_*` value, one `*Tick()` function under
  `#if APP_MODE == ...`, its setup in `USER CODE 2`, one runbook.
- The loop must stay free of blocking prompts; anything interactive belongs
  before it.
- Guarded: `APP_MODE`, the mode ticks, `wait_user`, `flag_control`,
  `flag_adc`, the `USER CODE 2` / `USER CODE WHILE` structure of `main()`.

## Related

ADR-0004 (execution model). ADR-0005 amends this one: the controller form is
chosen at run time from the menu, before the loop. `docs/architecture/README.md`,
"One file, one loop".
