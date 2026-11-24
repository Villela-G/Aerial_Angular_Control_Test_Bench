| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# Repository settings

**Runs**: the GitHub configuration that enforces the workflow, reproducible
with `gh api`. Applied in one go by `tools/repo-settings.sh <owner/repo>`;
re-run after any change to the checks.

## Purpose

Branch protection, merge strategy and labels are not in git; this runbook is
their source of truth for this repository.

## Prerequisites

Admin on the repository, `gh` authenticated. `REPO=LaCAR-PPGEE-UFSCar/<repo>`.

## Steps

1. Merge strategy: squash only, PR title as commit title, branch deleted on merge.
   ```bash
   gh api -X PATCH repos/$REPO -F allow_squash_merge=true -F allow_merge_commit=false \
     -F allow_rebase_merge=false -F delete_branch_on_merge=true \
     -f squash_merge_commit_title=PR_TITLE -f squash_merge_commit_message=PR_BODY
   ```
2. `develop` is the default branch, so `Closes #N` closes the issue when a PR
   merges into it (GitHub only closes issues from the default branch).
   ```bash
   gh api -X PATCH repos/$REPO -f default_branch=develop
   ```
3. `develop` protection: PR required, one code-owner approval, stale reviews
   dismissed, governance checks required, admins included.
   ```bash
   gh api -X PUT repos/$REPO/branches/develop/protection --input - <<'JSON'
   {"required_status_checks":{"strict":false,"contexts":["docs-header / check","adr-guard / check","runbook-check / check","pr-stack-guard / check"]},
    "enforce_admins":true,
    "required_pull_request_reviews":{"required_approving_review_count":1,"require_code_owner_reviews":true,"dismiss_stale_reviews":true},
    "restrictions":null,"allow_force_pushes":false,"allow_deletions":false}
   JSON
   ```
4. `main` protection: same as develop plus `pr-source / check` and
   conversation resolution.
   ```bash
   gh api -X PUT repos/$REPO/branches/main/protection --input - <<'JSON'
   {"required_status_checks":{"strict":false,"contexts":["pr-source / check","docs-header / check","adr-guard / check","runbook-check / check"]},
    "enforce_admins":true,
    "required_pull_request_reviews":{"required_approving_review_count":1,"require_code_owner_reviews":true,"dismiss_stale_reviews":true},
    "required_conversation_resolution":true,
    "restrictions":null,"allow_force_pushes":false,"allow_deletions":false}
   JSON
   ```
5. Labels: `feat`, `fix`, `docs`, `ci`, `adr`, `runbook`, `governance`.
   ```bash
   for l in feat:1D76DB fix:D73A4A docs:0075CA ci:5319E7 adr:B60205 runbook:0E8A16 governance:FBCA04; do
     gh api repos/$REPO/labels -f name="${l%%:*}" -f color="${l##*:}"; done
   ```
6. Project board: `tools/repo-settings.sh $REPO --board "<title>"` copies the
   org project "LaCAR board template" and links it. Then, in the UI, auto-add
   filter `is:issue is:open` for this repository only; PRs are never board
   items.
7. Releases: each `develop` → `main` merge gets
   `gh release create vN.0 --target main --title "vN.0 <name>" --generate-notes`.

## Expected result

`gh api repos/$REPO/branches/develop/protection` lists the four checks and
`required_approving_review_count: 1` with code owners.

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| A required check never runs on a PR | `governance.yml` not yet on the base branch | Merge the kit PR first, then add the contexts |
| Reusable workflow not found | Kit repository private and not shared | Make `LaCAR-PPGEE-UFSCar/.github` public, or allow access to its workflows in its Actions settings |
| Issue stays open (card stuck in In review) after its PR merged | `develop` is not the default branch | Step 2 |
| 422 on label creation | Already exists | Ignore, or PATCH it |
| The first PR shows no checks and the Actions tab has no run at all | GitHub did not start Actions for workflows that only came in the creation commit (seen on lacar_intro_to_git, 2026-10-10) | Push a throwaway branch with any change under `.github/workflows/`, delete it, then close and reopen the PR |
