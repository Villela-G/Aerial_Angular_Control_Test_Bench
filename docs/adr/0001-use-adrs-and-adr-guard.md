| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-11 |

# ADR-0001: Record structural decisions as ADRs, enforced by the adr-guard check

**Status**: Accepted
**Date**: 2026-09-11
**Deciders**: Guilherme Villela, André Carmona Hernandes

## Context

Two days of bench debugging in September 2026 came from a decision that lived
only in code comments (the motor boards were assumed to be duty-cycle driven,
they are ESCs reading 1–2 ms pulses). The team is two people working on two
machines; decisions taken on the bench reach the repository as commits with
no explanation and are rediscovered later. The governance reset of 2026-09-11
requires small PRs, which makes it even easier to change a structural choice
in passing.

## Decision

Structural decisions are written as ADRs under `docs/adr/`, numbered, one
decision per file, following `0000-template.md`. A manifest,
`.github/adr-guard.yml`, lists for each ADR the paths and symbols that embody
it. The `adr-guard` status check (`.github/workflows/adr-guard.yml`) fails
any PR into `develop` or `main` that changes a guarded path or symbol
without changing a file under `docs/adr/` or citing `ADR-NNNN` in the PR
body. The governance rules themselves (`.github/`, the branching section of
`CLAUDE.md`) are guarded by this ADR.

## Alternatives considered

- **Comments in code only** — that is the status quo that failed; comments do
  not carry the alternatives nor the reason.
- **Bot comment instead of a failing check** — chosen against on 2026-09-11:
  a reminder is ignored under bench pressure; a red check is not.
- **Wiki pages** — outside the PR flow, not reviewed, not versioned with code.

## Consequences

- Changing a guarded decision costs one extra page, on purpose.
- The manifest must be kept in sync when a decision moves in the code
  (renamed symbol, moved file); the ADR PR that changes the decision updates
  it.
- New structural decisions without a guard entry are not enforced; adding the
  entry is part of writing the ADR.

## Related

ADR-0002, ADR-0003, ADR-0004. Rules: `CLAUDE.md`, "Branching & PR workflow".
