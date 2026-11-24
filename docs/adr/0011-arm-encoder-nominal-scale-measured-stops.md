| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# ADR-0011: Arm angle on the nominal encoder scale (4800 counts per arm turn); the calibration measures the stops (supersedes ADR-0006)

**Status**: Proposed
**Date**: 2026-10-27
**Deciders**: Guilherme Villela, André Carmona Hernandes

## Context

ADR-0006 fitted the scale at every run from two points taken as exactly
±45°, and kept no nominal resolution in the code. Its premise was the
measurement of 2026-09-22 (`C,-608,617,734`, 1225 counts over 90°, about 4900
counts per turn), read as "the nominal 1600 is three times off". The review
of PR #28 (2026-10-13 and 2026-10-27) pointed out that the factor three is the
3:1 pulley between the arm and the encoder: the encoder gives 1600 counts per
turn of its shaft (400 lines ×4), so **4800 counts per arm turn**, and what
the two points do not know is where the stops really are.

The later runs agree with the nominal scale within 1.1 %:

| Run | Counts between the stops | On 4800 counts per turn |
|---|---|---|
| 2026-10-21, test A of #60 | 1200 to 1211 | ±45.0° to ±45.4° |
| 2026-10-26, A | 1213 | ±45.49° |
| 2026-10-26, V | 1208 | ±45.30° |
| 2026-10-26, P | 1209 | ±45.34° |
| 2026-09-22 (ADR-0006) | 1225 | ±45.94° |

Fitting the scale to ±45° turned the stop position into a scale error of
0.7 % to 2 % on every angle of the run, and reported the stops at exactly
45° when they were not.

## Decision

- The scale is the nominal one, a constant of the code:
  `ENC_COUNTS_PER_ENC_REV 1600` × `ENC_PULLEY_RATIO 3` =
  `ENC_COUNTS_PER_ARM_REV 4800`, `ENC_DEG_PER_COUNT` = 0.075°
  (`Core/Inc/arm_encoder.h`).
- The calibration at the two stops (`encoderCalibrate()`, before the loop,
  arm at the -45° stop, B1, at the +45° stop, B1) gives only the **zero**
  (midpoint of the two counts), the **sign** (positive angle is the +45°
  side whatever the counting direction, as in ADR-0006) and the **measured
  stop angle**, half the span on the nominal scale.
- A measured stop further than `ENC_STOP_TOL_DEG` (2°) from `ENC_STOP_DEG`
  (45°) is refused and the two points are asked again: arm not at the stops,
  or the encoder losing counts (the level shifter of #60 lost up to 85 %).
- The calibration line gains a fifth field:
  `C,c_neg,c_pos,dpc,stop` (`dpc` = signed degrees per count × 10000, now
  ±750; `stop` = measured stop angle × 100). `tools/bench_log.py` reads
  both the 4-field (ADR-0006) and the 5-field lines (amends ADR-0009).

## Alternatives considered

- **Keep ADR-0006** (scale fitted to ±45°) — hides the stop position inside
  the scale, so a stop at 45.5° reads as a 1.1 % error on every angle, and
  the stops are never seen to move.
- **Nominal scale and a single zeroing point** — loses the sign check and the
  stop measurement, which is the only run-to-run check of the encoder on the
  bench.
- **Store the measured stop angle as a constant** — the stops are measured
  at every run anyway, for free; a constant would go stale after a remount.

## Consequences

- Angles of runs fitted under ADR-0006 are 0.7 % to 2 % off; convert with
  the `C` line: `angle_new = angle_old × 750 / |dpc|`.
- The zero still assumes the stops are symmetric about the reference: an
  asymmetry shows only against an external reference (protractor, event
  camera, `encoder-ground-truth.md`).
- A change of encoder or pulley changes `ENC_COUNTS_PER_ENC_REV` or
  `ENC_PULLEY_RATIO` and needs this ADR revisited; the stop check will
  refuse the calibration until then.
- Guarded: `encoderCalibrate`, `countsToDeg`, `encDegPerCount`,
  `encZeroCounts`, `ENC_*` in `Core/Src/arm_encoder.c` and
  `Core/Inc/arm_encoder.h`; `encoderCalibrate` in `Core/Src/main.c`.

## Related

Supersedes ADR-0006. Amends ADR-0009 (`C` line). PR #28 review, #60 (test A,
level shifter). Runbooks `docs/runbooks/pid-controller.md` ("Encoder
calibration") and `docs/runbooks/encoder-ground-truth.md`.
