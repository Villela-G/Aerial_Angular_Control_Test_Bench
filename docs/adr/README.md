| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# Architecture Decision Records

An ADR records one **structural decision** of this repository: something that,
if changed later, changes how the rest of the code or the workflow has to be
written. Decisions live here so they are reviewed once, cited by number and
never rediscovered in a PR thread.

## When an ADR is required

- Any change to a path or symbol listed in `.github/adr-guard.yml`. The
  `adr-guard` status check fails a PR that touches them without adding or
  changing a file under `docs/adr/` or citing `ADR-NNNN` in the PR body.
- Any new decision of the same kind: motor drive model, execution model
  (bare metal / RTOS), control-loop timing, telemetry format, repository
  workflow. When in doubt, write the ADR; it is one page.

## How to write one

1. Copy `0000-template.md` to `NNNN-short-kebab-title.md` with the next
   number.
2. Fill Status, Context, Decision, Alternatives, Consequences, Related.
   Keep it to what a reader needs to change the decision safely.
3. Add the guarded paths/symbols of the decision to `.github/adr-guard.yml`
   under the same ADR number.
4. Add the row below and open the PR (`docs(adr): ...`).

Superseding: never edit a decision into something else. Write a new ADR, set
the old one to `Superseded by ADR-NNNN` and point the guard entry to the new
number.

## Index

| ADR | Title | Status |
|---|---|---|
| [ADR-0001](0001-use-adrs-and-adr-guard.md) | Record structural decisions as ADRs, enforced by the adr-guard check | Accepted |
| [ADR-0002](0002-motor-command-per-mil-direct-esc-drive.md) | Motor command as a per-mil control action with a 1 ms offset, direct ESC drive | Accepted |
| [ADR-0003](0003-serial-menu-once-before-the-loop.md) | Interactive setup before `while(1)`, timed loop, application mode chosen at compile time | Accepted |
| [ADR-0004](0004-bare-metal-hal-until-v1.md) | Bare-metal HAL super-loop until V1; RTOS evaluation open | Proposed |
| [ADR-0005](0005-controller-form-chosen-at-run-time.md) | The controller form is chosen at run time from the serial menu (amends ADR-0003) | Proposed |
| [ADR-0006](0006-arm-encoder-scale-from-two-point-calibration.md) | Arm angle scale from a two-point calibration at ±45°, no nominal resolution in the code | Superseded by ADR-0011 |
| [ADR-0007](0007-every-pr-closes-an-issue.md) | Every PR closes an issue, and the issue drives the project board | Proposed |
| [ADR-0008](0008-controllers-as-hal-free-modules.md) | Controllers are HAL-free modules behind one interface; `main.c` keeps the hardware | Proposed |
| [ADR-0009](0009-text-telemetry-format-v1.md) | Text telemetry format of V1 and its host logger (interim until the host-interface ADR) | Proposed |
| [ADR-0010](0010-governance-checks-from-the-org-kit.md) | Governance checks called from the org kit | Proposed |
| [ADR-0011](0011-arm-encoder-nominal-scale-measured-stops.md) | Arm angle on the nominal encoder scale (4800 counts per arm turn); the calibration measures the stops (supersedes ADR-0006) | Proposed |
