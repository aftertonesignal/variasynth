---
name: variasynth-provenance-review
description: >
  Review and record Variasynth independent-development provenance for DSP
  algorithms, source code, dependencies, submodule updates, examples,
  research papers, manuals, assets, names, presets, protocols, and material
  learned from the author's prior projects or other instruments. Use for
  "provenance", "license", "copyright", "trademark", "clean room", "can we
  copy this", "reuse code", "add dependency", "update submodule", "study a
  prior project", "competitor manual",
  "new Structure source", "asset review", or any external input to design or
  implementation.
---

# Provenance review

Support independent development with source provenance. Do not present this
engineering process as legal clearance or a strict legal clean room.

## Classify the input before using it

Classify each source:

1. **Preferred public foundation:** standards, papers, textbooks, original
   mathematics, and official platform specifications.
2. **Reusable licensed material:** source or assets with a verified license,
   exact revision, attribution duties, and compatible project use.
3. **Functional context only:** public competitor manuals or product behavior
   consulted for a narrow question and paraphrased without copying
   expression, layout, tables, ordering, presets, or terminology.
4. **Prohibited or uncertain:** proprietary firmware or source, binaries used
   for decompilation, ROM dumps, leaked or NDA material, factory presets or
   samples, extracted tables, unclear assets, or contributions with unknown
   rights.

Do not inspect category 4 further than necessary to identify and quarantine
the concern. Do not paste it into chat, issues, tests, or design notes.

## Record the research purpose

For every material external source, record:

- title and URL or stable identifier;
- author or publisher;
- access date;
- public, licensed, confidential, or uncertain status;
- license and exact revision when applicable;
- the narrow question for which it was consulted;
- the requirement or implementation it informed;
- whether code, data, assets, wording, or only functional facts were used; and
- confirmation that prohibited content was not imported.

Prefer links and original paraphrase over copied excerpts, screenshots,
tables, or diagrams.

## Review code and dependencies

Before adding or advancing a dependency:

1. verify the upstream repository and exact commit or release;
2. read the license text, not only a package catalog label;
3. identify static-linking, attribution, notice, source-offer, patent, and
   redistribution obligations;
4. inspect whether examples pull in material under different terms;
5. evaluate maintenance, platform, flash, SRAM, and real-time behavior;
6. pin the revision reproducibly;
7. preserve required license notices; and
8. update `docs/provenance.md`.

Treat a Git submodule diff as source-code adoption, not a routine version
bump. Do not advance `libDaisy` or `TinyUSB` incidentally while working on
Variasynth code.

Treat a prebuilt bootloader, DSP table generator, firmware utility, or linker
script as adopted executable/source material even when it is bundled inside an
already pinned dependency. Record its exact file hash, upstream release or
source basis, license, board-compatibility evidence, and recovery implications
before relying on it. Presence in libDaisy is not proof that a binary supports
the exact Seed3 revision.

For a small public algorithm, decide between an original derivation and
licensed reuse. If reusing, carry attribution and license obligations. If
deriving independently, document the mathematical source and test the
derivation against original expectations rather than a competitor preset.

## Handle the author's prior projects correctly

An earlier instrument project by the same author may provide general lessons
about:

- multitimbral state;
- voice lifecycle and allocation;
- real-time discipline;
- USB and host workflow; and
- prior symptoms observed by the same user.

Do not copy its code, tests, schemas, assets, parameter sets, or build
assumptions automatically. That project is Rust on a CM5 under GPL-3.0-only;
Variasynth is C++ bare-metal on a Seed3 under the MIT License. A useful
behavior still needs a Variasynth-specific
design, bounded implementation, tests, and explicit record.

When the user scopes research to that project's current repository, do not
inspect its history-preserving archive. Access to a history-preserving or
private repository does not itself authorize copying from it.

If a lesson from prior work informs Variasynth, record:

- the bounded behavior or failure mode studied;
- why the lesson is relevant to this platform;
- what was deliberately not transferred;
- how the C++ design differs; and
- the independent Variasynth evidence.

## Review identity and presentation

Check names, parameter groupings, UI structure, presets, diagrams, protocol
fields, and marketing language as protectable or source-sensitive expression,
not merely code-adjacent details.

Use the canonical original vocabulary: Part, Performance, Program, Layer,
Structure, Block, Expression, Track, and Pattern. Do not use third-party
brands for feature names or imply endorsement, compatibility, succession,
emulation, or cloning.

Do not overcorrect by deleting acknowledged lineage. It is accurate and
project-authorized to describe Variasynth's thesis as VAST-inspired and its
device workflow as functionally influenced by Elektron's machine-oriented
instruments when the reference is attributed, bounded, and paired with the
independent and unaffiliated status. Keep those references in explanatory
architecture and provenance prose, not as Variasynth feature branding.

Treat **Variasynth** as a working mark, not a cleared mark. Do not claim
trademark, patent, or freedom-to-operate clearance. Follow the project's
pre-release gate before substantial public branding or commercialization.

## Review AI-assisted material

Treat AI-generated code, DSP, prose, graphics, presets, and samples as
untrusted contributions:

- inspect for suspiciously distinctive names or structure;
- verify every asserted source and license;
- replace unverifiable citations;
- avoid claims that an opaque model output is inherently original; and
- subject it to the same technical and provenance tests as human work.

## Write the disposition

Use one of:

- **Approved for reuse** — exact material, revision, license, and obligations
  recorded.
- **Approved as functional research only** — no protected expression
  imported; bounded influence recorded.
- **Independent derivation recorded** — public mathematical sources and
  original implementation documented.
- **Rejected** — incompatible, unnecessary, restricted, or uncertain.
- **Needs counsel or owner decision** — legal or project-license ambiguity
  exceeds engineering review.

Update `docs/provenance.md` in the same logical change when code or assets are
accepted. Preserve uncertainty; documentation is a control, not a declaration
that all legal risk has disappeared.
