| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# Runbooks

A runbook is the step-by-step procedure to run **one** unit of behaviour of the
bench or of the repository, written so that someone who did not write the code
can execute it and know whether it worked. Rule: **every feature PR creates or
updates its runbook here, in the same PR.** The `runbook-check` status check
fails a `feat` PR that touches nothing under `docs/runbooks/`.

The size rule of the PR workflow is stated in runbooks: one PR = one unit of
behaviour = one runbook. If the change needs two runbooks, it is two PRs.

## How to write one

1. Copy `0000-template.md` to `<kebab-name>.md` (no number; runbooks are not
   a sequence).
2. Fill Purpose, Prerequisites, Steps, Expected result, Known failures. Quote
   console prompts verbatim (they are in Portuguese on purpose, the console is
   short by design).
3. Add the row below.

## Index

| Runbook | Runs | Since |
|---|---|---|
| [esc-calibration.md](esc-calibration.md) | Store the 2 ms / 1 ms ends in the ESCs (archived menu firmware) | archived |
| [motor-acquisition-sequence.md](motor-acquisition-sequence.md) | `APP_ACQUISITION`: 21 actions on the right motor, ADC at 100 Hz | V0 |
| [encoder-ground-truth.md](encoder-ground-truth.md) | `APP_ENCODER_GT`: right motor at 150, arm encoder counts streamed | V0 |
| [build-and-flash-cubeide.md](build-and-flash-cubeide.md) | Open, generate, build and flash the project in STM32CubeIDE | V0 |
| [pid-controller.md](pid-controller.md) | `APP_PID_CONTROL`: arm angle PID, form P, V or A from the menu, one telemetry line per tick (ADR-0009) | V1 |
| [open-a-feat-pr.md](open-a-feat-pr.md) | Branch, PR, review and merge of one feature | governance |
| [repo-settings.md](repo-settings.md) | Branch protection, merge settings, milestones and labels of the repository | governance |
| [uart-dma-telemetry.md](uart-dma-telemetry.md) | Console lines from the loop by DMA; check that no line is lost | V1 |
| [telemetry-logging.md](telemetry-logging.md) | Save a run to disk with `tools/bench_log.py`, check tick gaps, plot and compare | V1 |
