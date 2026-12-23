---
name: spec-drift-check
description: Performs a read-only drift check comparing living OpenSpec specifications (openspec/specs/) against current source code and recent git history in mixed-team brownfield repositories. Use before proposing a change on an existing capability, after large non-SDD merges, or before a release milestone on critical specs. Do not use to edit specs, modify source code, or review an unarchived change's diff (use sdd-change-review for active changes).
license: MIT
allowed-tools: Read Glob Grep Bash(git log:*) Bash(git status:*) Bash(openspec list:*)
metadata:
  author: openspec-sdd-kit
  version: "1.2"
---

# Living Spec Drift Check

## Role & Constraints
- Operate strictly **read-only**. Never rewrite specs or source code automatically — humans decide whether code or spec is authoritative.
- Scope the check to specific capabilities requested by the user (or high-risk living specs before a release). Never attempt to audit unspecced legacy modules.

## Procedure
1. **Enumerate target living specs:** Inspect `openspec/specs/<capability>/spec.md` (or run `openspec list --specs --json`).
2. **Inspect git timeline per capability:**
   ```bash
   git log -n 1 --format="%H %ci %s" -- openspec/specs/<capability>/spec.md
   git log --since="<spec-last-commit-date>" --stat -- <relevant-src-paths>
   ```
3. **Compare observable contracts:** For every `### Requirement:` and `#### Scenario:` in the living spec, verify whether current production code and automated tests still satisfy the exact contract (inputs, outputs, error states, limits, wire/API formats).
4. **Classify each requirement:**
   - **In Sync:** Implementation and tests match the living spec.
   - **Spec Stale (Code Evolved):** Code intentionally changed via non-SDD commits; living spec needs reconciliation.
   - **Code Regression (Spec Authoritative):** Code violates an invariant the spec requires.
   - **Dead / Removed Capability:** Code or public interface no longer exists.

## Output Format
Return a concise table per capability:

| Requirement | Status | Code Evidence (`file:line`) | Recommended Action |
|---|---|---|---|
| `<requirement name>` | `<classification>` | `<path:line>` | `<Reconcile spec / Open fix change / Remove obsolete spec>` |

Keep findings factual and brief so the maintainer can immediately decide next steps.
