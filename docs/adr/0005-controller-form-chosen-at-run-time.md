| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# ADR-0005: The controller form is chosen at run time from the serial menu (amends ADR-0003)

**Status**: Proposed
**Date**: 2026-09-22
**Deciders**: Guilherme Villela, André Carmona Hernandes

## Context

ADR-0003 fixes the application mode at compile time (`APP_MODE`) and leaves
no run-time menu on the lean line. On 2026-09-22 the arm angle PID gained a
second form: beside the positional PID (P + clamped integrator with one-sided
freeze + D) the firmware carries the incremental (velocity form) PID asked for
by André Carmona Hernandes, `du = Kp (e[k] - e[k-1]) + Ki Ts e[k] + (d[k] -
d[k-1])`, `u[k] = sat(u[k-1] + du)`, which accumulates on the saturated output
and needs no anti-windup. The point of having both is the side-by-side
comparison in the digital control course: same bench, same gains, same
disturbance, one run per form. Rebuilding and reflashing between the two runs
(the ADR-0003 way) breaks the comparison on the bench and is not what a
student session can afford. The temporary serial menu (`MENU_TEMP`, kept for
the ESC calibration) already runs once before `while(1)`.

## Decision

- Within the `APP_PID_CONTROL` build, the **controller form is selected at run
  time** from the serial menu: `0 PID posicao`, `1 PID velocidade`, `2 ESC`
  (ESC calibration returns to the menu). The choice is stored in `pidForm`
  and read by `pidStep()`, which dispatches to `pidStepPositional()` or
  `pidStepIncremental()`. With the menu compiled out, `PID_FORM_DEFAULT`
  applies.
- Everything else of ADR-0003 stands: the menu runs **once**, in `USER CODE
  2`, before `while(1)`; the application mode (acquisition, encoder ground
  truth, PID) is still chosen at compile time; the loop stays timed and free
  of blocking prompts; B1 inside the loop may only stop.
- The two forms share the error, the D term (on the measurement, filtered,
  clamped), the output bound `±PID_U_MAX` and the telemetry line
  `<mode>,angle,error,P,I,D,u`, tagged `P` or `V`, so their logs compare
  column by column.

## Alternatives considered

- **Compile-time `PID_FORM`, one build per form** — the ADR-0003 way; two
  flashes per comparison, no side-by-side run in a class session.
- **Two `APP_MODE` values** (`APP_PID_POSITIONAL`, `APP_PID_INCREMENTAL`) —
  same cost, and duplicates the setup code of the PID mode.
- **Only the incremental form** — loses the comparison, which is the
  educational content; the positional form is also the one already
  bench-tuned (2026-09-21).
- **Menu in the loop** — declined by ADR-0003 and still declined: blocking
  console I/O inside the 10 ms tick.

## Consequences

- One firmware, one flash, two controllers to compare; the runbook
  `pid-controller.md` describes the comparison run.
- Two `pidStep*()` code paths to keep consistent (same inputs, same bound);
  the dispatcher computes the D term once and hands it to both.
- `MENU_TEMP` is no longer only "delete before V1": the form selection needs
  a menu, so the menu survives into V1 in some shape (this ADR does not fix
  which). ADR-0003's "no runtime menu on this line" is amended to "a menu
  before the loop, once". Decided 2026-10-26: the temporary menu ships in V1
  as it is and is replaced before V2 (`TEMP(menu): DELETE before V2`).
- Guarded: `pidForm`, `PID_FORM_`, `pidStep`, `showMenu`, `menuRun` in
  `Core/Src/main.c`.

## Related

ADR-0003 (amended by this one). PR #27 (positional PID), PR #28 (incremental
PID and menu). Runbook `docs/runbooks/pid-controller.md`.
