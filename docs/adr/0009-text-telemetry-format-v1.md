| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# ADR-0009: Text telemetry format of V1 and its host logger (interim until the host-interface ADR)

**Status**: Proposed
**Date**: 2026-10-01
**Deciders**: Guilherme Villela, André Carmona Hernandes

## Context

The bench streams its telemetry as text lines on the ST-LINK VCP, by DMA
since PR #36. Until 2026-10-01 the PID line went out every 100 ms, carried no
tick, and the gains of a run lived only in the build; nothing on the host
saved the stream except a terminal. The control course needs samples 10 ms
apart (agreed with André Carmona Hernandes on 2026-09-29), logs that can be
compared between controller forms, and files a Python script can read.
`docs/architecture/host-interface.md` leaves "menu vs message protocol" open
for a future ADR; that decision is not taken here.

## Decision

- **One data line per 10 ms tick**, `<mode>,tick,angle,error,P,I,D,u`: mode
  tag (`P`, `V`, `A`, ...), tick since engagement, angle and error in tenths
  of a degree, P, I, D and u in per mil (the increment components × 100 for
  the incremental forms). Integers, commas, CRLF.
- **One header line per run**, `H,tag,Kp,Ki,Kd,Ts,dpc,base,max,setpoint`
  (gains × 1000, Ts in ms, dpc × 10000, actions in per mil, setpoint in
  tenths of a degree), printed blocking in the setup at engagement; the `C`
  line of the encoder calibration and `stop,<dropped>` at the end complete
  the run. Amended 2026-10-27 (ADR-0011): `C,c_neg,c_pos,dpc,stop`, the
  fifth field is the measured stop angle × 100; the logger still reads the
  4-field line of ADR-0006.
- **Acquisition run** (amended 2026-10-26, #65): `HA,<R|L>` once in the
  setup (driven motor), then one line per tick
  `AA,tick,step,action,adc,hall_r,hall_l` (step 1..21, action in per mil,
  raw ADC 0..4095, cumulative signed Hall counts of the right and left
  motors), then `stop,<dropped>`. 38 characters, every tick, pauses
  included. RPM is not computed on the board: the host chooses the window
  and the counts per revolution, because one count per 10 ms tick is about
  214 RPM.
- **The host saves.** `tools/bench_log.py` (Python, pyserial) stamps each
  line, decodes the data lines to a CSV, keeps `H`/`C`/`stop` in a JSON, and
  counts tick gaps against the firmware's drop counter. It lives in this
  repository, versioned with the firmware whose lines it reads, until the
  host-interface ADR picks a separate repository.
- **Interim.** This is the V1 text format. The host-interface ADR (menu vs
  protocol) supersedes it when it lands; nothing here pre-empts that choice.

## Alternatives considered

- **Blocks of 10 samples every 100 ms** — same bytes (33 % of the link vs
  36 %), 33 ms bursts, 100 ms latency, double buffer; only pays when lines
  grow or the link gets a per-packet cost. Kept as an option, not taken.
- **Binary framed messages now** — the host-interface question; too early.
- **Storage on the board** — F401 without SD; the host is the only place.
- **Terminal capture by hand** — what was done; loses lines, no metadata.

## Consequences

- 41 characters per tick are 3.6 ms of UART, 36 % of 115200 baud; the DMA
  path of ADR-0003/#36 is what makes one line per tick free for the tick.
- A log is self-describing: form, gains, encoder scale, drop count.
- Guarded: the telemetry `sprintf` formats in `Core/Src/main.c` (`H,%c`,
  `%c,%5lu,%5d`, `AA,%5lu`, `HA,`), `PID_TELEMETRY_DIV` in `Core/Inc/ctrl_pid.h`, and
  `tools/**`.

## Related

ADR-0003, ADR-0006, ADR-0008, ADR-0011. PRs #36, #45, #47; the acquisition lines in
the PR of #65.
`docs/architecture/host-interface.md`. Runbooks `telemetry-logging.md`,
`uart-dma-telemetry.md`, `pid-controller.md`, `motor-acquisition-sequence.md`.
