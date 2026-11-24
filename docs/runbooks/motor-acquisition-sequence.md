| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-11-09 |

# Motor acquisition sequence (`APP_ACQUISITION`, the default build)

**Runs**: steps the motor chosen in the menu through 21 control actions, 2 s
each, streaming at 100 Hz the action, the raw load-cell ADC value and the
cumulative Hall counts of both motors.
**Firmware**: `develop`, `APP_MODE APP_ACQUISITION` (default).
**Hardware**: ESCs on PA7 (right) and PB0 (left), load cell on ADC1 IN15
(PC5), motor Hall boards (2 × DRV5011 in quadrature per motor) on TIM4
(PB6/PB7) and TIM3 (PA6/PB5), ESCs calibrated (`esc-calibration.md`).

> **V1: left motor curve only.** The right motor Hall board shorted the
> Nucleo 3.3 V until it was fixed on 2026-11-09 (#71); the right motor curve
> (steps 3 and 4) is not measured yet.

## Purpose

Raw data for the static characterization of each motor: thrust vs action
(ADC) and RPM vs action (Hall), with the per-mil mapping (ADR-0002). The line
format is ADR-0009.

## Prerequisites

- ESCs calibrated and **unpowered** at the start.
- `tools/bench_log.py` (`telemetry-logging.md`); no other program on the VCP.
- Hall boards powered from the 3.3 V of the Nucleo: the DRV5011 output is
  push-pull at its supply voltage, so the timer pins never see more than 3.3 V.
- Safety: propellers on only from step 3; keep clear of the arm.

## Steps

1. **Build and flash** with the default `APP_MODE` (`build-and-flash-cubeide.md`).
2. **Motor identification and CPR, by hand** (ESCs unpowered, propellers off,
   a mark on each motor bell):
   1. Reset. Open a terminal, press B1, answer `0` (`Motor direito`), close
      the terminal. Start the logger:
      `python3 tools/bench_log.py --port /dev/ttyACM0 --out data`.
   2. Press B1 (`Ligue os ESCs...`: leave them off). The sequence streams
      for 44 s with the motors unpowered.
   3. Turn the **right** bell 10 full turns in one direction, then wait 2 s,
      then the **left** bell 10 turns.
   4. Let the sequence end (`stop,0`), or press B1.
   5. Check in the CSV: while turning the right bell only `hall_r` moves, and
      it ends near ±280 (10 × 28); then only `hall_l` moves, ±280. If the
      columns are swapped, swap `HALL_RIGHT_TIM` / `HALL_LEFT_TIM` in
      `Core/Src/motor_hall.c` and repeat. If the count is not 280, note
      `|Δ| / 10` here as the CPR and pass it as `--cpr`.
      Measured 2026-10-27, left motor: 285 counts in 10 turns, CPR 28
      (`--cpr 28`). Right motor, 2026-11-09: 196 counts in 7 turns, no reversal,
      after one of its two sensors was moved back (#71).
3. **Run, right motor** (propeller on, the load cell under the right motor):
   reset, terminal, B1, answer `0`, close the terminal, start the logger.
   **Power the ESCs**, wait for the arming beeps, press B1. Actions
   `0, 600, 900, 600, 200, 200, 500, 900, 900, 400, 0, 400, 500, 200, 500, 600, 900, 900, 500, 400, 0`
   run on the right motor, 2 s each plus 100 ms, the left one stays at 0.
   B1 aborts at any time (both motors to 0, `stop` line).
4. **Check that the driven motor is the one counted**: the motor that spins
   is the right one, `hall_r` grows with the action and `hall_l` stays near
   zero (or windmills slowly). If the left motor spins, or `hall_l` follows
   the action, the ESC or the Hall cable is on the wrong side: stop and fix
   the wiring before any curve.
5. **Run, left motor**: as step 3 with `1` (`Motor esquerdo`) and the load
   cell under the left motor; the mirror of step 4 must hold.
6. **Plot** each run:
   `python3 tools/bench_log.py --from-file data/<stamp>_AR.raw --out data --plot`
   (action, ADC, RPM of both motors over 100 ms; `--cpr`, `--rpm-window`).

## Expected result

- `HA,R` (or `HA,L`), then 4410 lines `AA,tick,step,action,adc,hall_r,hall_l`
  with ticks 0..4409 consecutive, then `stop,0`. The logger reports
  `tick gaps 0`, `firmware dropped 0`, and a table per step: action, mean
  ADC and the RPM of the driven motor on the second half of the step.
- RPM and ADC plateaus rise with the action and repeat for equal actions
  (steps 3, 8, 9, 17, 18 at 900); about 0 RPM at action 0.

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| `hall_r`/`hall_l` stay at 0 while the bell turns | Hall board without its 3.3 V, cable on other pins | Check the supply and PB6/PB7, PA6/PB5 |
| Count hovers around a value while turning | The two sensors are not in quadrature | Check the board; quadrature is assumed by the encoder mode. On the right board (2026-11-09) moving one sensor back took the reversals from 147 to 0 |
| Turning the right bell moves `hall_l` | Timers swapped | Swap the two `#define`s in `motor_hall.c` |
| The other motor spins | ESC signal cables swapped (PA7 is right) | Fix the wiring |
| Board resets or vanishes ("No STM32 target found", VDD near 0 V) with the right Hall board connected | Right Hall board or cable shorts the 3.3 V (seen until 2026-11-09, #71) | Disconnect it and check the board and its cable |
| Motor never starts, ESC beeping | ESC powered before reset, or not calibrated | Unpower, restart; run `esc-calibration.md` |
| Negative counts | Counting direction of that board | Expected; the logger uses the absolute value |
| `tick gaps` or `firmware dropped` not 0 | Second program on the port, or USB cable | One reader on the VCP; direct USB cable |
