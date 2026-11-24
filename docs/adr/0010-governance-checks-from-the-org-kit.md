| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# ADR-0010: Governance checks called from the org kit

**Status**: Proposed
**Date**: 2026-10-12
**Deciders**: Guilherme Villela

## Context

This repository wrote the lab governance checks first: workflows and scripts
triggered directly by `pull_request`, with check names of their own
(`docs-header`, `adr-guard`, `runbook-check`, `pr-stack-guard`,
`PR source is develop`), copied by hand into `event_camera` on 2026-09-28. Every lab repository had its own copy, so a fix to a check
had to be ported by hand. The org kit `LaCAR-PPGEE-UFSCar/.github` (public,
its ADR-0001) now hosts the checks as reusable workflows.

## Decision

The local copies are removed. `.github/workflows/governance.yml`, the caller
of `lacar_repo_template`, calls each check from the kit pinned to `@main`.
Required status checks: `docs-header / check`, `adr-guard / check`,
`runbook-check / check`, `pr-stack-guard / check` on `develop`, plus
`pr-source / check` on `main`, applied by `tools/repo-settings.sh`.

## Alternatives considered

- **Keep the local copies** — every lab-wide fix ported by hand.
- **Copies in the template's layout (vendored)** — same names as the other
  repositories, but still one copy per repository.

## Consequences

- A change to a check is one PR in the kit and reaches this repository on its
  next PR; nothing here changes.
- The switch is a protection change: `tools/repo-settings.sh` runs right
  before this PR merges.
- If the kit becomes private, every check here fails ("workflow was not
  found"): it must stay public.

## Related

ADR-0001 (adr-guard); ADR-0001 of `LaCAR-PPGEE-UFSCar/.github`.
