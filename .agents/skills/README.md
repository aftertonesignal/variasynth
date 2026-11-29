# Variasynth agent skills

This directory is the canonical, provider-neutral home for Variasynth
procedural playbooks. `AGENTS.md` holds the small set of facts and invariants
needed on every turn; each skill holds a repeatable workflow loaded only when
its description matches the task.

Provider-specific discovery links or settings belong in ignored local
directories such as `.claude/` or `.codex/`. Do not fork the canonical skill
content between agent products.

## Format

Each skill lives at `.agents/skills/<name>/SKILL.md`. Its YAML frontmatter has
exactly two fields:

```markdown
---
name: example-skill
description: >
  State what the skill does and include concrete phrases or scenarios that
  should trigger it.
---

# Example skill

Procedural guidance follows.
```

The directory name must equal `name`. Keep trigger information in
`description`; the body is loaded only after routing.

## Authoring rules

- Put always-true project rules in root `AGENTS.md`.
- Put per-task procedures, checklists, gates, and failure paths in a skill.
- Treat skills as executable ways of working, not project memory. Exclude
  current hashes, connected-device state, one experiment's measurements,
  chronological narrative, and a transient next action.
- Put current hardware state in `HANDOFF.md` or a dated
  experiment record, never in a skill that should remain valid after the next
  flash.
- Put accepted architecture in `docs/architecture.md`, product decisions in
  the charter with their entry in `docs/decisions.md`, evidence
  in `docs/experiments/`, and history in `JOURNAL.md`; skills
  should route agents to those sources instead of copying them.
- `HANDOFF.md`, `JOURNAL.md`, dated handoffs, and `planning/` are local,
  git-ignored working notes. A skill may name them, and must read correctly
  when they are absent: without them no device state is known.
- Anchor procedures to stable file paths and symbols. Avoid brittle line
  numbers.
- Explain why a gate exists and what evidence releases it.
- Include negative space: unsafe shortcuts, unsupported claims, and the
  alternative workflow.
- Prefer 80–220 focused lines. A fragile hardware procedure may exceed that
  modestly when the safety sequence must remain self-contained; otherwise
  split the skill or link to canonical project documentation before it becomes
  a second architecture manual.
- Do not duplicate long tables already maintained in `docs/`.
- Add a new skill to the index in root `AGENTS.md`.

## Validation

Run the shared skill validator on every skill:

```sh
for skill in .agents/skills/*/; do
  python3 /path/to/skill-creator/scripts/quick_validate.py "$skill"
done
```

Then check links and stale paths from the repository root:

```sh
rg -n 'TODO|process_block|crates/|cargo (build|test|fmt|clippy)|phase_fold|two_structure|dsp_probe|callback_setup_benchmark' \
  AGENTS.md .agents/skills --glob '!README.md'
git diff --check
```

Paths, build commands, and platform assumptions copied from another project
are not allowed.
