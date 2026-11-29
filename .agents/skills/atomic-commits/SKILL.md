---
name: atomic-commits
description: >
  Plan, split, stage, describe, verify, and publish Variasynth changes as one
  logical change per commit. Use for "commit", "stage changes", "git add",
  "commit message", "split this diff", "push", "publish", "prepare a PR",
  "atomic commit", or any request that turns workspace changes into Git
  history.
---

# Atomic commits

Preserve the reason for each change in history and keep every commit
independently reviewable, revertible, and bisectable.

## Inspect before staging

Run:

```sh
git status --short --branch
git diff --stat
git diff
git diff --check
```

Treat pre-existing changes as user work. Determine which paths and hunks
belong to the requested change before staging anything. Never use `git add -A`
as a substitute for that determination.

## Define one logical change

Bundle implementation, directly coupled tests, and the documentation required
to make that same behavior accurate. Split work when:

- either half could be accepted or reverted independently;
- two unrelated subsystems changed;
- a diagnostic instrument and a later hypothesis-driven fix are both present;
- a hardware result was obtained after the implementation commit and deserves
  its own evidence checkpoint;
- formatting or generated drift touches unrelated files; or
- the subject needs an unrelated second clause joined by "and."

Keep together:

- an interface change and the call sites required to compile;
- a DSP correction and the regression that proves its intended property;
- a new skill and its required `AGENTS.md` index entry; and
- a documentation correction that is inseparable from the behavior changed.

## Respect experimental chronology

Do not rewrite history so an uncertain hypothesis appears to have been known
in advance. A useful Variasynth sequence is:

1. add bounded instrumentation;
2. record the controlled hardware observation;
3. implement the correction supported by that evidence; and
4. record the acceptance or rejection run.

Each step can be a separate commit when it produces a coherent state. This
makes audio regressions and firmware hashes traceable.

## Stage deliberately

Use explicit paths or interactive hunks:

```sh
git add AGENTS.md .agents/skills
git add -p firmware/src/engine/engine.cpp
git diff --cached --stat
git diff --cached
```

Confirm that ignored builds, `.toolchains/`, and `artifacts/` are not staged.
Submodule changes must be intentional and accompanied by provenance and
license review.

## Write the message

Use a short, verb-led subject in present tense:

```text
agents: add embedded-audio workflow playbooks

Explain why the repository needs the change, which invariant or repeated
failure mode it protects, and why the chosen boundary is appropriate.

Record non-obvious tradeoffs, evidence, and deliberately deferred work. The
diff shows what changed; the body should preserve why.
```

Prefer a subsystem prefix such as `engine`, `dsp`, `usb`, `tools`,
`diagnostics`, `docs`, `agents`, or `build`. Keep the subject near 70
characters and omit a trailing period.

Do not invent issue references, sign-offs, or co-author identities.

## Verify the staged state

Run the smallest complete verification appropriate to the commit:

```sh
git diff --cached --check
make test
```

For firmware or render-path work, also run:

```sh
make firmware
```

Documentation-only or skill-only commits do not require an unrelated hardware
flash. Validate the affected skill folders and links instead.

After committing:

```sh
git show --stat --oneline HEAD
git status --short --branch
```

Push only the intended branch and verify the remote ref. Never amend or
force-push a commit already published to `main` unless the user explicitly
authorizes history rewriting.

## Recover from an over-broad stage

Before committing, unstage selected paths without discarding their contents:

```sh
git restore --staged path/to/file
```

Use `git add -p` to rebuild the intended commit. Avoid destructive reset or
checkout operations on a shared, dirty workspace.
