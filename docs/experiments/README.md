# Experiment records

Each file here answers one engineering question with evidence. A record names
its question, the fixture and gates declared before the run, what was
observed, what was inferred, what stayed unresolved, and the decision. The
format is described in
[the experiment-record playbook](../../.agents/skills/variasynth-experiment-record/SKILL.md).

Read a record as dated evidence. It describes the source and the hardware on
its date, not today. Later records supersede earlier ones and say so. A
measurement taken on a development machine is not a measurement of the
instrument, and a record says which it is.

## Conventions

- **Decisions.** Numbered decisions such as D-035 are listed in
  [`../decisions.md`](../decisions.md).
- **Boards.** Two development boards appear as Seed 1 and Seed 2. Records
  identify them by placeholder instead of by serial number:

  | Placeholder | Stands for |
  | --- | --- |
  | `SEED1-USB-SERIAL`, `SEED2-USB-SERIAL` | serial reported by the running application |
  | `SEED1-DFU-SERIAL`, `SEED2-DFU-SERIAL` | serial reported by the Daisy bootloader |
  | `SPARE-SEED-FACTORY-SERIAL` | serial reported by a spare board's factory application |

  The serial `200364500000` belongs to the STM32 ROM bootloader and is the
  same on both boards. USB location identifiers and DFU paths describe ports
  on the development bench.
- **Captures and images.** Raw captures and built images are not in Git.
  Records keep their filenames, sizes, and hashes.
