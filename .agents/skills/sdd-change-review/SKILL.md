---
name: sdd-change-review
description: Performs a fresh, read-only independent code review of an active OpenSpec change's git diff against its delta specs, Non-Goals, design decisions, verification.md checks, and the repository's AGENTS.md guardrails. Use when the code tasks of a Tier M or Tier L OpenSpec change are complete, before hardware or manual checks and before archiving (supersedes openspec-verify-change when configured as a lifecycle action) or when an independent defect review is requested. Do not use to edit code, write specs, review non-software deliverables (use non-sw-review), or check living specs against legacy code (use spec-drift-check).
license: MIT
allowed-tools: Read Glob Grep Bash(git diff:*) Bash(git status:*) Bash(git log:*)
metadata:
  author: openspec-sdd-kit
  version: "1.5"
---

# Fresh Read-Only Code Review

## Role & Constraints
- Operate strictly **read-only**. Do not modify source files, tests, configs, or specs.
- Run from a **fresh context** (no prior implementation conversation) to avoid self-review bias.
- When configured as a lifecycle action, this skill covers both OpenSpec change verification (completeness/correctness) and `AGENTS.md` / stack defect auditing — do not double-run `openspec-verify-change` alongside it.

## Inputs to Read
1. Repository `AGENTS.md` (engineering guardrails, verification commands, and any `## Workflow Overrides` review checks).
2. Active change artifacts under `openspec/changes/<change-name>/`:
   - `proposal.md` (Goals and explicit **Out of Scope / Non-Goals**)
   - `specs/**/spec.md` (all `ADDED`, `MODIFIED`, and `REMOVED` deltas; note `skip_specs: true` in `.openspec.yaml` if present)
   - `design.md` (including resolved decisions and resource/concurrency notes)
   - `tasks.md`
   - `verification.md`, if present (`[HIL]` and `[manual]` checks; `open` is normal at this point)
3. Current code and test diff (`git diff` against base branch/commit, plus `git status` for untracked files).
4. Optional review checklist: if `AGENTS.md` names a review checklist (a file or another skill), load it on demand and apply it alongside the checklist below.

## Review Checklist (3 Dimensions)
1. **Completeness (Spec Conformance & Anti-Reward-Hacking):**
   - Every `ADDED` and `MODIFIED` requirement + `WHEN`/`THEN` scenario has real, non-stubbed behavior and deterministic test coverage (or a `[compile-check]` task, or a `[HIL]` / `[manual]` check in `verification.md`); every `REMOVED` behavior and obsolete symbol is cleanly removed.
   - Tests genuinely assert observable contracts without weakening prior assertions or mocking away the unit under test.
   - Hardware and manual checks: would each check in `verification.md` really prove its scenario, and are its steps correct and complete against the code?
2. **Correctness (Boundaries, Guardrails & Silent Bugs):**
   - Check empty/zero inputs, max bounds, malformed inputs, partial-state recovery (`reset`/cancel), error counters/codes, and consecutive calls.
   - Verify zero violations of every invariant and `## Workflow Overrides` rule in `AGENTS.md`.
   - Audit narrowing/sign conversions, endianness assumptions, undefined behavior, resource leaks, and concurrency hazards.
3. **Coherence (Scope & Non-Goals Discipline):**
   - Confirm the diff stays strictly within `proposal.md` Goals and respects every listed **Non-Goal / Out of Scope** item (no unrequested refactors or helpfulness creep).

## Output Format
Return the report to the caller; this skill never writes files. When the active preset asks for review evidence, the caller saves the report verbatim as `openspec/changes/<change-name>/review.md` so it is archived with the change.

Start with a one-line verdict:
- **`Verdict: No Critical/High findings.`** or
- **`Verdict: Blocked — N Critical / M High finding(s).`**

Then name the reviewed range: `Reviewed: <base-commit>..<head-commit>`. For a repeat review after fixes, review only the new range and state for each earlier finding whether it is resolved.

Group findings by severity (`Critical`, `High`, `Medium`, `Low`), each with:
- Short title
- Exact `file:line` reference
- Violated spec requirement, Non-Goal, or `AGENTS.md` guardrail
- Concrete failure mode and minimal recommended fix
