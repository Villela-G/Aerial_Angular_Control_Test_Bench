| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-13 |

# ADR-0007: Every PR closes an issue, and the issue drives the project board

**Status**: Proposed
**Date**: 2026-09-29
**Deciders**: Guilherme Villela, André Carmona Hernandes

## Context

On 2026-09-28 the two GitHub Projects boards of the organization had issues of
one repository on the board of the other, a pull request sitting in the
Backlog column as if it were new work, and administrative tasks (a
scholarship's paperwork) filed as issues of a firmware repository. Three
mechanisms produced that: items created inside a board become issues of the
last repository used; a board with "Auto-add" for pull requests receives every
PR with the status of a new item; and a PR that does not cite its issue leaves
the issue's card where it was, so the board no longer tells what is in review.
The boards were cleaned and their auto-add filters restricted to the
repository's open issues (`is:issue is:open repo:educational_aerial_bench`). The rule that keeps them clean has to be
written down, since it is a habit of the people, not a setting.

## Decision

- **Every unit of work starts as an issue** in the repository it belongs to,
  with an assignee, and its card moved to In progress on the project board.
- **Every pull request closes its issue**: the PR body cites `Closes #N`
  (`Fixes`, `Resolves` are equivalent). With that link the board's
  automations move the issue to In review when the PR opens, to Done when it
  merges, and close it.
- **Pull requests are not board items.** The board's auto-add filter is
  `is:issue is:open` for the repository only; the issue card, with its linked
  PR and reviewers, is the review queue. The personal review queue is
  GitHub's "review requested" list, fed by `CODEOWNERS`.
- **Tasks without code** (purchases, bureaucracy, meetings) are draft items
  on the board, never repository issues.

## Alternatives considered

- **PR cards on the board** — needs a hand move from Backlog to In review at
  every PR (the "Item added" automation has one status for everything), and
  shows the PR and its issue side by side.
- **Issues optional, PR is the unit** — loses the board as the place where
  work is planned before code exists, and reviewers lose the "why" that lives
  in the issue thread.
- **A separate admin repository for non-code tasks** — more than the current
  volume needs; draft items cover it.

## Consequences

- A PR without `Closes #N` is a review defect; the reviewer asks for it before
  reviewing the code.
- The PR body's "What changes" block opens with the `Closes #N` line. The
  template file is left as is: `.github/pull_request_template.md` has no
  header table and the `docs-header` check has no exemption for it yet.
- Board configuration (auto-add filter, column automations) is UI-only; the
  runbook `repo-settings.md` records the expected values.
- Guarded: `.github/pull_request_template.md`; the "Branching & PR workflow"
  section of `CLAUDE.md` (also under ADR-0001).

## Related

ADR-0001 (governance). `event_camera` ADR-0002 is the same decision. Runbook `docs/runbooks/open-a-feat-pr.md`. Boards:
https://github.com/orgs/LaCAR-PPGEE-UFSCar/projects/2 (bench),
https://github.com/orgs/LaCAR-PPGEE-UFSCar/projects/3 (event camera).
