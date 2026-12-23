---
name: sdd-change-review
description: Performs a fresh, read-only independent code review of an active OpenSpec change's git diff against its delta specs, design decisions, and the repository's AGENTS.md guardrails. Use when the code tasks of a Tier M or Tier L OpenSpec change are complete, before hardware or manual checks and before archiving (supersedes openspec-verify-change when configured as a lifecycle action) or when an independent defect review is requested. Do not use to edit code, write specs, or check living specs against legacy code (use spec-drift-check for living spec drift).
license: MIT
allowed-tools: Read Glob Grep Bash(git diff:*) Bash(git status:*) Bash(git log:*)
metadata:
  author: openspec-sdd-kit
  version: "1.4"
---

# Fresh Read-Only Code Review

## Role & Constraints
- Operate strictly **read-only**. Do not modify source files, tests, configs, or specs.
- Run from a **fresh context** (no prior implementation conversation) to avoid self-review bias.
- When configured as a lifecycle action, this skill covers both OpenSpec change verification (completeness/correctness) and `AGENTS.md` / stack defect auditing — do not double-run `openspec-verify-change` alongside it.

## Inputs to Read
1. Repository `AGENTS.md` (engineering guardrails and test commands).
2. Active change artifacts under `openspec/changes/<change-name>/`:
   - `proposal.md`
   - `specs/**/spec.md` (all `ADDED`, `MODIFIED`, and `REMOVED` deltas; note `skip_specs: true` in `.openspec.yaml` if present)
   - `design.md` (including resolved decisions and resource/concurrency notes)
   - `tasks.md`
   - `verification.md`, if present ([HIL] and [manual] checks; `open` is normal at this point)
3. Current code and test diff (`git diff` against base branch/commit, plus `git status` for untracked files).
4. Optional review checklist: if `AGENTS.md` names a review checklist (a file or another skill), load it on demand and apply it alongside the checklist below.

## Review Checklist
1. **Spec conformance:** Every `ADDED` and `MODIFIED` requirement + `WHEN`/`THEN` scenario has matching behavior and deterministic test coverage (or a `[compile-check]` task, or a `[HIL]` / `[manual]` check in `verification.md`); every `REMOVED` behavior and obsolete symbol is cleanly removed.
2. **Boundary & error paths:** Check empty/zero inputs, max bounds, malformed inputs, partial-state recovery (`reset`/cancel), error counters/codes, and consecutive calls.
3. **Engineering guardrails (`AGENTS.md`):** Verify zero violations of every listed repo invariant.
4. **Silent bugs & portability:** Audit narrowing/sign conversions, endianness assumptions, undefined behavior, resource leaks, and concurrency hazards.
5. **Test integrity:** Confirm tests assert real observable contracts without weakening prior assertions.
6. **Hardware and manual checks:** Would each check in `verification.md` really prove its scenario, and are its steps correct and complete against the code?

## Output Format
Return the report to the caller; this skill never writes files. When the active preset asks for review evidence, the caller saves the report verbatim as `openspec/changes/<change-name>/review.md` so it is archived with the change.

Start with a one-line verdict:
- **`Verdict: No Critical/High findings.`** or
- **`Verdict: Blocked — N Critical / M High finding(s).`**

Then name the reviewed range: `Reviewed: <base-commit>..<head-commit>`. For a repeat review after fixes, review only the new range and state for each earlier finding whether it is resolved.

Group findings by severity (`Critical`, `High`, `Medium`, `Low`), each with:
- Short title
- Exact `file:line` reference
- Concrete failure mode or violated contract
- Minimal recommended fix
