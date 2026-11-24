| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-15 |

# ESC calibration (serial menu option 1)

**Runs**: stores the 2 ms (full) and 1 ms (minimum) pulses in one or both ESCs.
**Firmware**: the archived menu firmware, tag `archive/feat-andre_from_bench_firmware` (the lean line on `develop` has no calibration mode yet; re-adding it is a V1 feature). **Hardware**: NUCLEO-F401RE, ESC signal
pins on PA7 (right, TIM1 CH1N) and PB0 (left, TIM1 CH2N), ESC power switched by
hand. No optocoupler (ADR-0002).

## Purpose

An ESC learns its throttle window at power-on: it must see the full pulse when
powered, then the minimum pulse. The bench uses 1..2 ms (control action 0..1000
per mil, ADR-0002), so calibration writes action 1000, then 0.

## Prerequisites

- **Propellers removed.** The motor beeps and may twitch.
- ESCs **unpowered**, board flashed and connected on the ST-LINK VCP
  (115200 8N1), a terminal open.
- Nothing else connected to PA7/PB0.

## Steps

1. Reset the board. LD2 blinks for a second, the console prints
   `Pronta. Botao abre menu.`
2. Press the blue button B1. The menu prints `Bancada` and options 0–6;
   at `Opcao: ` type `1`.
3. At `Motor d/e/a: ` type `d` (right), `e` (left) or `a` (both). The
   outputs are stopped.
4. `1. Sem helices, motores DESLIGADOS. Botao -> 2 ms`: check the propellers
   are off and the ESCs are unpowered, press B1. The chosen channel(s) now
   output 2 ms, the other 1 ms.
5. `2. Ligue, bips, botao -> 1 ms`: power the ESCs, wait for the confirmation
   beeps, press B1. Both channels drop to 1 ms.
6. `3. Bips, botao`: wait for the second beep sequence, press B1. The outputs
   are disabled.
7. The console prints `Ligue os ESCs. Botao inicia aquisicao motor dir (reset -> menu).`
   Power-cycle the ESCs (they need to arm again after calibration). Either
   continue with `motor-acquisition-sequence.md` or reset the board.

## Expected result

Beep sequences at steps 5 and 6 as described in the ESC manual. After a power
cycle with the outputs at rest (action 50, 1.05 ms) the ESC arms and the motor
stays still.

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| No beeps at step 5 | ESC did not see the full pulse | Check PA7/PB0 wiring and that `OCNPolarity` is HIGH (no optocoupler) |
| Motor spins at step 5 | ESC was already armed (powered before step 4) | Unpower, restart from step 1 |
| Continuous beeping after step 6 | ESC unarmed: it does not see a valid minimum | Power-cycle with the outputs at rest; if it persists, the 1.0 ms minimum may be out of the ESC range, see ADR-0002 (1.1 ms with the former optocoupler) |
