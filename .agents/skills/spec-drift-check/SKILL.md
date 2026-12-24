---
name: spec-drift-check
description: Performs a read-only drift audit comparing living OpenSpec specifications (openspec/specs/) and active changes against current source code, tests, deliverables, and git history in brownfield repositories. Use before proposing a change on an existing capability, after large non-SDD merges, or before a release milestone on critical specs. Do not use to edit specs, modify source code, or review an unarchived change's diff (use sdd-change-review or non-sw-review for active changes).
license: MIT
allowed-tools: Read Glob Grep Bash(git log:*) Bash(git status:*) Bash(openspec list:*)
metadata:
  author: openspec-sdd-kit
  version: "1.3"
---

# Living Spec Drift Check

## Role & Constraints
- Operate strictly **read-only**. Never rewrite specs or source code automatically — humans decide whether code or spec is authoritative.
- Scope the check to specific capabilities requested by the user (or high-risk living specs before a release). Never attempt to audit unspecced legacy modules.

## Procedure
1. **Read repo rules:** Inspect `AGENTS.md` (honoring any `## Workflow Overrides`).
2. **Enumerate target living specs and active changes:** Inspect `openspec/specs/<capability>/spec.md` (or run `openspec list --specs --json`) and `openspec/changes/`.
3. **Inspect git timeline per capability:**
   ```bash
   git log -n 1 --format="%H %ci %s" -- openspec/specs/<capability>/spec.md
   git log --since="<spec-last-commit-date>" --stat -- <relevant-src-paths>
   ```
4. **Compare observable contracts:** For every `### Requirement:` and `#### Scenario:` in the living spec, verify whether current production code (or deliverables) and automated tests (or eval rubrics) still satisfy the exact contract (inputs, outputs, error states, limits, wire/API formats).
5. **Classify every discrepancy into one of four buckets:**
   - **Spec Stale (Undocumented / Evolved Behavior):** Code or deliverables intentionally changed via non-SDD commits; living spec needs reconciliation.
   - **Code Regression (Spec Authoritative):** Implementation violates an invariant the living spec requires.
   - **Unverified Requirement:** Documented in `openspec/specs/` and implemented, but lacks automated test or rubric coverage.
   - **Stale Active Change / Dead Capability:** An active folder in `openspec/changes/` appears already shipped or abandoned, or a living spec describes a removed interface.

## Output Format
Order findings by severity (`High`, `Medium`, `Low`) and return a concise table per capability:

| Severity | Requirement / Item | Bucket | Evidence (`file:line`) | Recommended Action |
|---|---|---|---|---|
| `<High/Med/Low>` | `<requirement or change>` | `<bucket>` | `<path:line>` | `<Reconcile spec / Open fix change / Add test / Archive or delete>` |

Keep findings factual and brief so the maintainer can immediately decide which items to sync.
