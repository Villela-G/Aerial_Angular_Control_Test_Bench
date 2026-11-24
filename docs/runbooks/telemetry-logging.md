| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# Telemetry logging on the host

**Runs**: one bench run saved to disk as `.raw`, `.csv` and `.json`, with the
tick gaps counted and checked against the firmware's `stop,<dropped>`.
**Firmware**: `feat/host-telemetry-logger` (any `APP_MODE`; the PID mode is
the one with the `H` header). **Host**: Python 3.9+, `pyserial`; `matplotlib`
only for `--plot` and `--compare`.

## Purpose

The board streams text lines by DMA (ADR-0009): `C` once after the encoder
calibration, `H` once at engagement, one data line per 10 ms tick
`<mode>,tick,angle,error,P,I,D,u`, and `stop,<dropped>` at the end. A
terminal shows them and loses them. `tools/bench_log.py` stamps each line with
the host time, decodes the data lines into a CSV, keeps the header and the
calibration in a JSON beside it, and reports every tick gap. The acquisition
run (`HA`, `AA` lines, `motor-acquisition-sequence.md`) goes to a `_AR`/`_AL`
CSV, and the summary adds the mean ADC and the RPM per step.

## Prerequisites

- `pip install pyserial` (`matplotlib` for the plots).
- The VCP port name: `/dev/ttyACM0` on Linux, `COM<n>` on Windows. No other
  terminal open on it.
- Firmware with the `H` line (#45 or later). Older firmware still logs, the
  JSON just has no header.

## Steps

1. Start the logger **before** pressing the first B1, so the `C` and `H` lines
   are captured:
   ```bash
   python3 tools/bench_log.py --port /dev/ttyACM0 --out data
   ```
   The logger only reads the port. The menu needs a digit typed on the
   console, so: open a terminal, answer the menu (the controller option),
   close the terminal, then start the logger before the ESC/B1 step. The
   prompts that follow pass through the logger and stay in the `.raw` file.
2. Run the experiment as in `pid-controller.md`. The logger prints nothing
   until the run ends.
3. Press **B1** to stop. The firmware prints `stop,<dropped>`, the logger
   closes the files and prints the summary: lines, form and gains from `H`,
   encoder scale from `C`, tick gaps and whether they match the firmware's
   drop count. Ctrl-C ends the capture the same way without the stop line.
4. Plot the run:
   ```bash
   python3 tools/bench_log.py --from-file data/<stamp>_V.raw --out data --plot
   ```
   (`--plot` also works directly on the live capture.) Three panels: angle
   with the setpoint, error, u with P, I, D.
5. Compare forms: one run per menu option, same gains, same setpoint, then
   ```bash
   python3 tools/bench_log.py --compare data/<a>_P.csv data/<b>_V.csv data/<c>_A.csv
   ```

## Expected result

For a 60 s run: `.csv` with 6000 rows and consecutive ticks, `.json` with the
header decoded (`kp`, `ki`, `kd`, `ts_s`, `setpoint_deg`, `base`, `max`), the
calibration (`deg_per_count` ±0.075, `stop_deg` near 45.3), `gaps: []`, `stop_dropped: 0`,
`consistent_with_stop: true`. The `.raw` is the byte-for-byte capture.

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| `no H line` in the summary | Logger started after engagement, or firmware older than #45 | Start the logger before the first B1 |
| `tick gaps > 0`, `firmware dropped 0`, mismatch | Lines lost on the host: another program on the port, slow USB, terminal open | Close the terminal; use the logger alone |
| `tick gaps == firmware dropped > 0` | The DMA path dropped lines (line longer than the tick, stuck DMA) | See `uart-dma-telemetry.md` |
| `bad lines > 0` | Setup prompts or garbage at power-up; harmless if the data count is right | Ignore, or check the `.raw` |
| `pyserial missing` | Not installed | `pip install pyserial` |
| Permission denied on `/dev/ttyACM0` | User not in `dialout` | `sudo usermod -aG dialout $USER`, log in again |
