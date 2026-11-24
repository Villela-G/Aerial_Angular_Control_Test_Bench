| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# Encoder ground truth (`APP_ENCODER_GT`)

**Runs**: holds the right motor at action 150 and streams the arm encoder
counts every 10 ms, to compare the encoder with an external reference (event
camera, protractor).
**Firmware**: `develop`, built with `APP_MODE APP_ENCODER_GT` (`-DAPP_MODE=1`).
**Hardware**: right ESC on PA7, arm encoder (LPD3806, open collector) on TIM5
(PA0/PA1), wired straight to the pins: the internal pull-ups do the work, no
level shifter or external pull-up.

## Prerequisites

- ESCs calibrated and unpowered at the start; propellers on if the arm must
  move, off if only the encoder is being checked by hand.
- Terminal logging (one 10-character line per tick).

## Steps

1. Build with `APP_MODE APP_ENCODER_GT`, flash, reset. LD2 blinks 1 s; outputs
   at action 0.
2. Power the ESCs, wait for the arming beeps, press **B1**.
3. Hold the arm at the reference and press **B1** again: the encoder is zeroed,
   LD2 blinks fast, the run starts after 2 s.
4. The right motor goes to action 150 and one line per tick prints the counts
   (`%8ld`). Angle of the arm in degrees = counts × 360 / 4800 (0.075° per
   count: 1600 counts per encoder turn, 3:1 pulley, ADR-0011).
5. Reset to stop.

## Expected result

Counts change monotonically as the arm moves; 4800 counts per arm turn
(1600 per turn of the encoder shaft). Without propellers, move the arm by hand
and check the sign and the scale: stop to stop is about 1210 counts (±45.3°
to ±45.5° on 2026-10-26).

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| Counts stay at 0 | Encoder wiring, TIM5 not counting | Check PA0/PA1 and the encoder supply |
| Counts jump by large steps | Noise on A/B | Shorter cable, check ground; the TIM5 input filter (5, `.ioc`) is already on |
| Fast moves lose counts in one direction | A level shifter or external pull-up between the encoder and PA0/PA1 (lost up to 85 % of the counts, #60) | Wire A/B straight to PA0/PA1 |
