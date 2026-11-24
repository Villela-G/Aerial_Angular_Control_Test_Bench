| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-15 |

# Host interface: serial menu vs message protocol

**Status**: open question, raised 2026-09-11. A future ADR decides it.

## What runs today

A printed menu on the ST-LINK VCP (115200 8N1): the firmware prints options,
reads a digit, prompts for parameters, then streams short integer lines
(`A[xxxx]`, `new_U[ n]`, CSV) during the experiment. It only prints channels
(encoder counts, ADC raw); there is no command/reply structure and no host
software beyond a terminal.

## The alternative

Talk like a Pixhawk does: no menu, a message protocol. The board publishes
telemetry messages at fixed rates and accepts command messages; a host
application (its own repository, developed in parallel) plots, logs and sends
commands. Students interact with the bench through the host tool, or through
the protocol directly.

| Option | Gains | Costs |
|---|---|---|
| Keep the menu | zero host software; readable in a terminal; smallest firmware | not scriptable; interactive prompts inside an embedded loop; prints scale badly |
| Full MAVLink | QGroundControl for free (plots, parameters, logs); known to VANT students | heavy library for the F401; protocol far larger than the bench needs |
| Lean custom protocol (framed binary, a dozen message ids) | small; fits the F401; teaches framing/CRC | a host platform must be built (plotting, logging, parameter set) |

## An interface repository

Proposed: a separate repository for the host side (Python, plotting and
logging), started now and developed alongside the firmware. It would also be
the place where the event-camera acquisition code (issues #12, #13) is
integrated later, since that runs on the host.

## Questions to answer in the ADR

- Which messages does V1 actually need (telemetry: angle, motor speeds, force,
  action; commands: set action, start/stop experiment, set controller gains)?
- Does the lean protocol keep a text fallback for the digital control course,
  or does that course keep the menu build (see execution-model.md, option 3)?
- Who owns the interface repository and how do releases pair with firmware
  versions (`vN.0` on both)?

## Related

ADR-0003 (menu once before the loop), [execution-model.md](execution-model.md).
