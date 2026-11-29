# Persistent last-known Performance

**Date:** 2026-08-15
**Status:** installed on Seed 1; initial durable-restoration smoke passed;
non-default, active-audio, and Standalone acceptance gates remain open

## Question

Can Seed 1 retain one complete, device-authoritative Performance across reset
and power loss without changing the accepted `BOOT_SRAM` placement, allowing a
stale host snapshot to overwrite the device implicitly, or disturbing analog
audio while a state transaction is committed?

## Product contract

The durable unit is the current canonical Performance: all four Programs, the
four-Part MIDI receive map, and global stereo-motion state. Notes, sounding
voices, envelopes in flight, pitch bend, Channel Pressure, transport state,
diagnostic counters, and audio history remain volatile.

Only an explicitly acknowledged Program or Performance Apply changes durable
device state. Ordinary MIDI CC gestures do not write flash. The Standalone
continues to query device authority on reconnect, and a restored DAW or host
snapshot remains local until the musician presses Apply. Patch and Performance
names remain Mac library metadata; after reconnect the controller may recover a
name only by matching the exact canonical device content.

## Storage boundary

The accepted application remains stored from QSPI `0x90040000`, copied to SRAM,
and executed there. The final 64 KiB QSPI block is reserved explicitly for
mutable control state:

| Region | Address range | Role |
|---|---|---|
| Application and immutable resources | `0x90040000`--`0x907f0000` | bootloader-managed payload |
| Persistent control partition | `0x907f0000`--`0x90800000` | last-known Performance journal |

The first two 4 KiB erase sectors in the control partition form the initial
journal. Each contains four fixed 1,024-byte record slots. The remaining 56 KiB
is reserved and unused. Build, attestation, and packaging checks must treat
`0x907f0000` as the application ceiling even though the Daisy DFU alternate is
larger.

This is not a user Patch bank, Project filesystem, sample store, or update
staging area. Direct QSPI execution remains rejected and cannot write through
libDaisy's QSPI driver; durable product state is enabled only for the accepted
SRAM-executed product surfaces.

## Record and transaction

Each record is encoded fieldwise and contains storage schema, canonical
Performance schema, monotonically increasing journal generation, protocol
revision, exact 708-byte Performance payload, payload fingerprint, record CRC,
and a commit marker programmed last. C++ object layout and padding are never
stored.

On boot, every fixed slot is scanned. The highest-generation record whose
header, marker, CRC, fingerprint, schema, and decoded musical ranges all pass
becomes initial Engine and protocol authority. An empty journal loads the
compiled Factory Performance at revision 1. A corrupt or interrupted newest
record falls back to the preceding valid record. If a nonempty journal has no
valid record at all, startup uses Factory state and a later explicit Apply may
replace the damaged journal; it does not manufacture a last-known claim.

For an Apply, the existing render-boundary publication occurs first. The main
loop then writes and read-verifies one complete journal record before placing
the acknowledgement on USB MIDI. Consequently:

- power loss before the commit marker restores the previous valid record;
- power loss after the marker but before acknowledgement restores the new
  complete record and reconnect reconciliation discovers it; and
- an acknowledgement means both live publication and durable readback passed.

No erase, program, CRC scan, or QSPI access is reachable from the audio
callback. If a durable write fails after live publication, the firmware must
not send a successful acknowledgement; it must reset into the preceding valid
record rather than continue with split volatile and durable authority.

## Host fixture and gates

The portable journal is tested against a NOR-flash model enforcing erase and
one-to-zero programming:

1. empty storage returns no candidate and changes no byte;
2. a complete state and revision round-trip exactly;
3. invalid Performances are rejected before storage mutation;
4. every truncated body and partial commit-marker write restores the preceding
   complete record;
5. corrupt CRC, fingerprint, schema, range, and commit fields fail closed;
6. journal rollover erases only a sector that does not contain the latest valid
   record;
7. interrupted rollover preserves the latest record;
8. generations and restored protocol revisions remain monotonic; and
9. the full Release, sanitizer, controller, direct-compatibility, USB
   `BOOT_SRAM`, and analog `BOOT_SRAM` suites pass with clean layout checks.

## Hardware fixture and gates

The first live run uses Seed 1 only after the candidate is committed and
packaged through the existing single-Seed guard. It does not reinstall the
bootloader or involve Seed 2.

1. Entry state, application hash, padded CRC, source commit, and current
   authoritative Performance are recorded before programming.
2. The application writer touches only the application origin; the persistent
   partition is not a separate DFU target.
3. With Bitwig closed, one deliberately non-default Performance containing a
   non-default MIDI map is applied and acknowledged.
4. Read-only query before reset returns the exact revision and fingerprint.
5. Button reset, USB-power removal/reconnection, and a second button reset each
   restore the exact Performance, MIDI map, revision, and fingerprint.
6. A separate Factory Performance Apply is acknowledged and survives one reset,
   proving replacement rather than one fortunate read.
7. One Apply during an eight-voice fixture produces no callback miss, render
   over-budget increment, queue overflow, resynchronization, non-finite sample,
   capture gap, or audible discontinuity; analog `CC 100` remains at or below
   70% and `CC 103` retains at least 30% headroom.
8. Reopening the Standalone queries and displays the restored device state
   without silently applying its own saved snapshot.

A real interrupted erase/program trial is deferred unless a spare board is
available; exhaustive host cut-point injection is required but is not reported
as a physical power-interruption measurement. Application-update preservation
is likewise a separate later gate if it would require an otherwise unnecessary
second firmware write.

## Entry identity

- **Source:** local `main` at `2b30876`, 21 commits ahead of `origin/main`, plus
  the pre-existing dirty controller, documentation, and test worktree recorded
  in `HANDOFF.md`.
- **Submodules:** libDaisy `9498417add4a4c76bc10737d5e9f43750a4da639`;
  TinyUSB `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- **Installed Seed 1 image:** 179,668-byte analog schema-2 `BOOT_SRAM` BIN
  `a1f38f70d67e17613e790be459b3b58cf5245327c10454f57c36c12397fb9c82`,
  padded CRC `0x9a84a86b`.
- **Hardware state:** no inventory, query, reset, DFU entry, MIDI write, or
  programming action has occurred for this persistence slice.

## Host/static result

The candidate implements one portable `PerformanceJournal` behind an abstract
NOR surface and one accepted-platform QSPI adapter. The final QSPI block is
excluded consistently from host CRC capacity, firmware attestation, and the
post-link placement verifier. Persistence is compiled only for analog
`BOOT_SRAM`; USB audio cannot yet tolerate a blocking QSPI erase in its
main-loop clock owner, and rejected `BOOT_QSPI` cannot write QSPI while
executing there.

That target alone advertises capability bit 5, `PersistentPerformance`.
Controller sessions retain the optional discovery flag and the protocol probe
prints it explicitly, while the installed older schema-2 image remains
compatible without claiming that its acknowledgements survive power loss.

The journal fixture passed exact round trip, invalid-state rejection,
all-invalid recovery, corruption fallback, monotonic revision, full rollover,
interrupted rollover, and 748 byte-level interruption points across the
744-byte body plus four-byte commit marker. Release and combined ASan/UBSan
host suites passed 24/24; controller Release and sanitizer suites passed 4/4.
`control_trajectory_probe --self-test` and `render_benchmark` passed. Cortex
symbol-range disassembly found no QSPI or journal call in `AudioCallback` or
`ApplyPendingMidiEvents`; the calls occur in main-loop protocol completion.

Build results:

| Surface | Result |
|---|---|
| analog `BOOT_SRAM` persistent candidate | passed; 189,200-byte BIN, SHA-256 `32a9fb35673c67508111a16f148b9854415dbe450767c208343d668665b76c7d`, padded 196,608-byte CRC `0xe0720115` |
| USB `BOOT_SRAM` feature baseline | passed; 164,380-byte BIN, SHA-256 `2b93c07272a9d083becfc6766bfe2ea4bdc8ec5b05453fab2deb3c779bf1bc6d` |
| rejected analog `BOOT_QSPI` comparison | passed static placement only at 179,812 bytes, SHA-256 `dd32caf7db0131f47f61d0217c07dfa99ee7fc7bd5fccfc068860c5122b9c20c`; persistence deliberately absent |
| USB direct compatibility | expected non-gating failure; 163,636 bytes, 32,564 bytes over internal flash; persistence absent |
| QSPI CRC self-test | passed zero, first-sector, exact-ceiling, and one-byte-over-ceiling boundaries |
| `git diff --check` | passed |

No boot bundle was created because the firmware source is intentionally still
uncommitted, and the packager correctly requires committed provenance. No Seed
was touched. The candidate is therefore not yet installed or hardware-
accepted.

## Seed 1 installation and initial durable-restoration smoke

The persistence change was committed as
`1db888fbed5be3eeb4e6b88bf1a1783338206141`. A fresh guarded build reproduced
the declared 189,200-byte BIN exactly:

- BIN SHA-256
  `32a9fb35673c67508111a16f148b9854415dbe450767c208343d668665b76c7d`;
- ELF SHA-256
  `325f0d17a4c6b695b0ed09e5f17ee7524d90c1105f23dbbf890c66083149aaf5`;
- normalized map SHA-256
  `1f44daf196ca81a14c326e969738163feb446a9c5721980f3444f8531fc59178`;
- attested length 196,608 bytes; and
- padded CRC `0xe0720115`.

The content-addressed bundle and fake-device refusal suite passed. Entry was
Seed 1 alone in normal mode at IOKit location `0x03113000`, USB serial
`SEED1-USB-SERIAL`, revision 1, fingerprint `0x77c2ade6`, and
`persistent_performance=0`. Only Seed 1 then entered Daisy DFU at path
`3-1.1.3`, serial `SEED1-DFU-SERIAL`. The single-Seed guard passed first in
preflight-only mode and then wrote the bundle once at QSPI `0x90040000`. The
pinned internal-flash bootloader was not rewritten, and the separately owned
control partition beginning at `0x907f0000` was not a programming target.

After reset, Seed 1 returned as `Variasynth Analog` at the same location and
serial. Three cold-start frames matched `0xe0720115`. A read-only state query
returned revision 1, fingerprint `0x77c2ade6`,
`persistent_performance=1`, and zero rejected transfers.

One deliberately identical complete-Performance Apply was then acknowledged.
It changed no sound or MIDI assignment but advanced authority to revision 2,
retaining fingerprint `0x77c2ade6`. This creates an observable journal record:
compiled Factory fallback would restart at revision 1, while a successful
journal restore must return revision 2. The following sequence passed:

1. button reset: revision 2 / `0x77c2ade6`, durable capability present, zero
   rejects, and three matching CRC frames;
2. USB-power removal and reconnection: the same authority and three matching
   CRC frames; and
3. a second button reset: the same authority and three matching CRC frames.

The final normal-mode session was `12622100138533`. A passive post-power
diagnostic captured 10 complete reports with zero incomplete reports, voices,
queue depth, applied batch, steals, non-render load, callback misses, queue
overflows, render-over-70 increments, service-limit hits, or
resynchronizations. Maximum complete-callback and render load were both 1%.
The raw MIDI log is
`artifacts/persistent-last-performance-20260815/post-power-idle-midi.log`,
SHA-256
`3568801971212dfd3e1a13e323b530ec2e43ac84b143b3072a9ba70ab3c4a67a`.

This proves the installed firmware, capability advertisement, one real QSPI
journal transaction, and revision restoration across reset and complete USB
power loss. Because the stored musical bytes intentionally matched the
compiled Factory Performance, it does **not** satisfy the predeclared
non-default-Performance/MIDI-map row. No notes or active-audio transaction were
sent, Factory replacement was not exercised, and the Standalone was not
opened. Those rows remain open rather than being inferred from the successful
installation smoke.

## Gate disposition

| Gate | Result |
|---|---|
| Storage and authority contract | Passed host review; hardware semantics pending |
| Portable journal and cut-point tests | Passed |
| Durable capability advertisement and controller propagation | Passed host/static |
| Application-partition static checks | Passed |
| Host and sanitizer regression | Passed |
| USB and analog `BOOT_SRAM` builds | Passed |
| Seed 1 installation and attestation | Passed; one guarded application write and four 3/3 CRC boots |
| Reset and power-cycle restoration | Passed for revision-preservation smoke; declared non-default musical content remains Not run |
| Active-audio persistence transaction | Not run |
| Standalone reconciliation | Not run |
