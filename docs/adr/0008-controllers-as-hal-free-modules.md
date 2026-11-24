| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# ADR-0008: Controllers are HAL-free modules behind one interface; `main.c` keeps the hardware

**Status**: Proposed
**Date**: 2026-09-29
**Deciders**: Guilherme Villela, André Carmona Hernandes

## Context

Until 2026-09-29 the two PID forms, their constants, the encoder line, the
console helpers and the three mode ticks all lived in `main.c`, inside the
`USER CODE` sections, next to the CubeMX-generated init code. It worked for
one controller; V2 plans several controllers and a HIL simulator, and V3
hands the code to students who must read and modify a controller without
touching the hardware setup. A controller written against HAL handles cannot
be compiled on a PC, so it cannot be tested against a simulated arm, which is
the exercise the course wants. PR #8 (2026-09-11, closed) proposed a weak
symbol interface; weak symbols choose the controller at link time, one per
firmware, and ADR-0005 has since chosen the controller at run time from the
menu.

## Decision

- **One interface**, `Core/Inc/controller.h`: a `controller_t` with `name`,
  `tag`, `tel_scale`, `reset(self, angle)`, `step(self, error, angle)` and
  the three telemetry terms `tel_p/i/d`. The tick in `main.c` calls `reset()`
  at engagement and `step()` every 10 ms, prints `tag`, `tel_*` and `u`, and
  never looks inside a controller. Selection is a pointer to an instance,
  set by the menu.
- **Controller files include no HAL header.** `ctrl_pid.c` (both PID forms,
  `ctrl_pid.h` with the `PID_*` constants) depends on `controller.h`,
  `<stdint.h>` and `<math.h>` only, so it compiles with a host `gcc` as it
  does for the board. Any new controller follows: one `ctrl_<name>.c`, one
  `controller_t` instance, one line in the menu.
- **Hardware stays in `main.c`**, or in bench modules that wrap the HAL
  (console, arm encoder, motor command): the generated init, the handles,
  `Motor_SetDutyCycle` (ADR-0002), the mode ticks and the loop (ADR-0003).
  A controller receives numbers (error, angle) and returns a number (u).
- **Regression by telemetry.** A refactor that moves code across this
  boundary changes no telemetry line: the log before and after, with the same
  gains and setpoint, is the acceptance test.

## Alternatives considered

- **Weak symbols** (PR #8) — one controller per link, invisible to a reader
  who does not know the linker; incompatible with the menu selection of
  ADR-0005.
- **Everything in `main.c`** — the state until now; no host build, no second
  controller without another `#if`.
- **A full module split now** (modes in `app_*.c`, console, encoder, motor
  in their own files) — desirable, but it moves symbols guarded by ADR-0002
  and ADR-0003; it comes in its own PRs with those ADRs revised.

## Consequences

- New files in `Core/Src` and `Core/Inc` are compiled by STM32CubeIDE without
  touching the `.cproject`, and are never overwritten by a regeneration.
- The `PID_*` constants move to `ctrl_pid.h`; the runbook keeps their names.
- A host build of the controllers against a simulated arm becomes possible
  (`test/`, follow-up PR), and can run in CI.
- Guarded (to add to `.github/adr-guard.yml` on the rebase): paths
  `Core/Inc/controller.h`, `Core/Inc/ctrl_pid.h`, `Core/Src/ctrl_pid.c`; the
  ADR-0005 symbols `pidStep`, `pidForm` no longer exist in `main.c`: its
  entry becomes `ctrl`, `ctrlPid`, `showMenu`, `menuRun`.

## Related

ADR-0002, ADR-0003, ADR-0005. PR #8 (closed). Runbook
`docs/runbooks/pid-controller.md`.
