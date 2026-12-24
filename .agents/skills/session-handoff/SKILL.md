---
name: session-handoff
description: Persists a concise, ground-truth multi-session handoff file (PROGRESS.md under 80 lines) inside an active OpenSpec change folder before ending a session, switching machines, or resetting context mid-feature. Use during Tier L or multi-session changes when context approaches saturation or before pausing an autonomous/remote run. Do not use for completed changes ready to archive (archive directly instead) or for editing production code.
license: MIT
allowed-tools: Read Write Glob Bash(git status:*) Bash(git log:*) Bash(openspec status:*)
metadata:
  author: openspec-sdd-kit
  version: "1.0"
---

# Multi-Session Handoff (`PROGRESS.md`)

## Role & Constraints
- Ground every fact in real repository state (`git status`, `git log`, test output) — never rely on conversation memory alone.
- Keep `openspec/changes/<change-name>/PROGRESS.md` strictly **under 80 lines** so the incoming fresh session starts with clean context and zero bloat.
- `PROGRESS.md` is an ephemeral bridge file; remove it when archiving the change.

## Procedure
1. Read `AGENTS.md` (honoring any `## Workflow Overrides`), run `git status` and `git log -n 5 --oneline`, and inspect `openspec/changes/<change-name>/tasks.md`.
2. Ensure completed items in `openspec/changes/<change-name>/tasks.md` are accurately checked off `[x]`.
3. Write or update `openspec/changes/<change-name>/PROGRESS.md` with four compact sections:
   - **Header:** Change folder, Git branch, timestamp, and current stage (`Explore | Propose | Apply | Review | Ready to Archive`).
   - **1. Completed Tasks & Ground Truth:** Checked tasks with commit hashes and last verification harness result (`PASS` / `FAIL`), exact **Next Task**, and explicit **STOP Boundary** (where the next session must pause for human review).
   - **2. Tactical Discoveries & Gotchas:** Subtle codebase/hardware/source quirks, constraints, or dead ends already tried and rejected so the next session never repeats them.
   - **3. Exact Startup Instructions:** The exact 2–4 files the next fresh session should open first (`AGENTS.md`, active change spec/tasks, and target files) plus the verification command to run after the next task.
4. Return a 1-line starter prompt the user (or an autonomous runner) can paste into a fresh session to resume cleanly.
