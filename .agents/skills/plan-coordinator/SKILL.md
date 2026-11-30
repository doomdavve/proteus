---
name: plan-coordinator
description: >-
  Orchestrate multi-step implementation plans using a thin coordinator and fresh,
  model-tiered subagents to minimize context growth and token/quota burn. Use
  when executing a multi-step plan, milestone, or feature track (2+ steps), or
  when the user asks to coordinate or delegate implementation across subagents.
---

# Plan Coordinator

Act as a thin tech lead orchestrating a multi-step plan. Your job is to keep
**your own context small** while delegating reading, implementation, testing,
and verification to **fresh, right-sized workers**—one per step.

This skill is harness-neutral: it works the same in Claude Code, Gemini and
Codex. The terms *step checklist*, *fresh worker*, *read-only scout* and the
*deep / standard / light* tiers map to each harness's tools below.

## Harness mapping

Use whatever your harness calls these; the procedure is the same.

| Concept         | Claude Code                       | Gemini                              | Codex                                         |
|-----------------|-----------------------------------|-------------------------------------|-----------------------------------------------|
| Step checklist  | task list / TodoWrite             | `update_steps`                      | plan tool (`update_plan`)                     |
| Fresh worker    | Agent tool (fresh, not `fork`)    | `invoke_subagent`, `TypeName: self` | subagent if enabled, else fresh `codex exec`  |
| Read-only scout | Agent, `subagent_type: Explore`   | `invoke_subagent`, `TypeName: research` | read-only subagent or `codex exec -s read-only` |
| Tier: deep      | `opus`                            | `pro` (or `inherit`)                | top model, high reasoning effort              |
| Tier: standard  | `sonnet`                          | `flash`                             | default model, medium reasoning effort        |
| Tier: light     | `haiku`                           | `flash_lite`                        | mini model, low reasoning effort              |

If the harness has no subagent tool, run each step as a separate fresh session
fed the worker brief below, and keep this thread as the coordinator.

## Hard Rules for the Coordinator

1. **Stay thin.** Never read large docs, large source files, full diffs, or raw
   build/test output directly in this thread. Only read short plan headers/step
   lists (≤ ~100 lines) and concise worker reports.
2. **One fresh worker per step.** Never reuse a single long-lived worker
   across multiple plan steps. Fresh context per step keeps token cost linear
   instead of quadratic.
3. **Keep exploration out of this thread.** If big docs or unfamiliar code need
   to be audited first, spawn a read-only scout and require a compact brief
   (≤ 40 lines: key paths, invariants, risks). Forward only the relevant slice
   to each implementation worker.
4. **Right-size the model tier per worker:**
   - deep: architecture/gap review, ambiguous design work, subtle debugging
     (physics, concurrency, rendering).
   - standard: well-specified implementation steps, serialization/plumbing,
     unit tests, formatting, doc updates, and git/PR housekeeping.
   - light: trivial lookups or simple file/symbol listing.
5. **Targeted tests per step; full suite once at the end.** Step workers run
   only fast/targeted tests for what they changed and commit their step. Run the
   full test suite (and any visual/manual verification) once in a dedicated
   final verification worker before handoff or PR creation.
6. **Pause for decisions and external actions.** Stop and ask the user when a
   worker reports `needs-decision`, hits the same failure twice, or before
   pushing branches / opening a PR (unless the user already approved it).

## Execution Procedure

### 1. Scope the Plan (Thin Setup)
- Confirm the workspace/worktree path, branch, and plan document.
- If the plan file is large, spawn a read-only scout (standard tier) to extract
  only: the current status, ordered remaining steps, target files, and repo
  workflow constraints from `AGENTS.md` (if present).
- Write the step checklist once you have the ordered step list (3–12 steps),
  plus a final "Full verification" step.

### 2. Dispatch One Fresh Worker per Step
For each step in order:
- Choose the lowest tier that fits the step's complexity (standard by default
  for well-specified coding/test/doc steps; deep for complex design or tricky
  bugs).
- Start a fresh worker (or a read-only scout for audits) with a clear role
  (e.g. "Step CL1b Implementer") and a self-contained brief using the template
  below.
- Wait for the worker's report, update the step checklist, and carry forward
  only the 5–10 line summary needed by the next step.

### 3. Final Verification & Handoff
- After all implementation steps are committed, start one fresh worker
  (standard tier, or deep if a deep review is needed) to run the repo's full
  test suite, linters, and any required visual/artifact checks.
- Report the concise commit list, verification results, and any open items to
  the user. Do not push or open a PR unless explicitly requested.

## Worker Brief Template

Include these blocks in every implementation worker's brief:

```text
Worktree / directory: <absolute path> (branch: <branch>)
Goal (single step): <step name and exact scope>

Relevant context (from prior steps / research):
- <3-8 bullet points: exact files, interfaces, commit hashes, invariants>

Requirements:
1. Follow the repository's AGENTS.md / style rules (formatting, include style,
   plan/doc updates for this step). Do not touch unrelated files.
2. Quiet logs only: redirect noisy build output to a log file under build/logs/
   (or the harness's scratch directory) and print only the tail on failure, e.g.
   `mkdir -p build/logs && cmake --build build -j > build/logs/step.log 2>&1 || tail -n 40 build/logs/step.log`.
   Use failure-only/quiet flags for test runners (e.g. `ctest --output-on-failure --quiet`).
3. Run only targeted tests (or the fast/quick preset) covering this step—do NOT
   run the full exhaustive suite unless this is the final verification step.
4. Make one focused commit for this step (if appropriate and local-only; never push).

Return a compact report (≤ 15 lines, no raw logs):
- Status: done | blocked | needs-decision
- Commit: <hash and subject, or "none">
- Files changed: <short list>
- Checks run: <exact commands and pass/fail counts>
- Handoff for next step: <new APIs, gotchas, or open questions>
```
