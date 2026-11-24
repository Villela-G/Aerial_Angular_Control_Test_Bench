| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# ADR-0006: Arm angle scale from a two-point calibration at ±45°, no nominal resolution in the code

**Status**: Superseded by ADR-0011 (2026-10-27: the factor three was the 3:1 pulley; the scale is nominal again and the calibration measures the stops)
**Date**: 2026-09-22
**Deciders**: Guilherme Villela, André Carmona Hernandes

## Context

Until 2026-09-22 the arm angle was `counts * 360 / PPR_GT` with `PPR_GT 1600`
and the TIM5 counter zeroed by hand at the reference. The first two-point
measurement on the bench gave `C,-608,617,734`: 1225 counts between the -45°
and +45° marks, 0.0735° per count, about 4900 counts per turn. The nominal
1600 was three times off, so every angle in the earlier `APP_ENCODER_GT` logs
was three times too large, and nothing in the firmware could have told. The
encoder's real resolution, its counting direction and the zero all depend on
how it is mounted on the arm, which the students may change.

## Decision

- The arm angle is `angle = (counts - zero) * deg_per_count`, with both
  parameters taken **at every run on the bench**: the arm is held at
  `-ENC_CAL_DEG` and B1 pressed, then at `+ENC_CAL_DEG` and B1 pressed
  (`encoderCalibrate()`, before the loop). Scale = `2 * ENC_CAL_DEG / (c_pos -
  c_neg)`, zero = midpoint of the two counts.
- The **sign convention follows the marks**: positive angle is the
  `+ENC_CAL_DEG` side whatever the counting direction of the encoder.
  `PID_DIRECTION` then only relates motor mixing to that convention.
- **No nominal resolution lives in the code.** `PPR_GT` is removed;
  coincident counts are refused and the two points asked again. The measured
  value is documentation (this ADR, the runbook, the code comment), not a
  constant the controller uses.
- The fit is printed once, `C,c_neg,c_pos,dpc` (`dpc` = degrees per count ×
  10000), so any log can be converted and the mounting checked run to run.

## Alternatives considered

- **Correct `PPR_GT` to the measured value** — hides the same class of error
  the next time the mounting or the encoder changes; and the zero would still
  be a single hand-held point.
- **Single zeroing plus nominal scale** — the situation that produced the 3×
  error.
- **Store the calibration in flash** — saves two button presses per run, but
  a stale fit after a remount is worse than two presses; kept as a possible
  improvement (see PR #28), not the decision.

## Consequences

- Two more B1 presses and two marks on the bench before every controller
  run; the runbook documents them.
- Two points cannot show non-linearity or backlash, and an error in the marks
  becomes a scale or zero error; a third point or a warning on a `dpc` far
  from the last run are open improvements.
- `docs/architecture.md` still quotes 1600 counts per revolution in two
  places; that text follows this ADR in the next docs alignment.
- Guarded: `encoderCalibrate`, `ENC_CAL_DEG`, `countsToDeg`,
  `encDegPerCount`, `encZeroCounts`, `PPR_GT` in `Core/Src/main.c`.

## Related

PR #28. Runbook `docs/runbooks/pid-controller.md`, "Encoder calibration".
Measurement of 2026-09-22 recorded there.
