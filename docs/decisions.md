# Decisions

Source, tests, and documents cite numbered decisions such as D-035. This page
lists them, each reduced to the rule it stands for. The numbering is not
contiguous.

Where a decision rests on measurement, the evidence is a dated record under
[`experiments/`](experiments/). A new or amended decision is the maintainer's
to make.

| ID | Status | Decision |
| --- | --- | --- |
| D-008 | Committed | Third-party instruments inform functional research only. Code, assets, terminology, interaction design, presets, and identity are original. |
| D-016 | Committed | Variasynth pairs V.A.S.T.-inspired synthesis depth with a machine-oriented four-Part workflow in the manner of Elektron instruments. Both are bounded functional inspirations, not compatibility, origin, or implementation claims. |
| D-018 | Committed | Direct execution from the STM32H750's 128 KiB of internal flash is a recoverable prototype deployment, not the firmware ceiling. Internal flash is reserved for boot and recovery, and the application is stored in external QSPI flash. |
| D-019 | Committed | The accepted application placement is stored in QSPI and executed from SRAM (libDaisy's `BOOT_SRAM`). Direct execution from QSPI (`BOOT_QSPI`) is rejected on measured complete-callback load, and a hybrid is unopened. Two limits travel with this decision: external-memory contention is a reasoned deferral and not a measurement, and update atomicity under a real power interruption has not been run. |
| D-022 | Committed | The boot-managed application-layout decision is complete. Direct-flash margin is prototype margin and not catalog capacity. |
| D-028 | Committed | 480 MHz is the analog performance-development baseline; 400 MHz remains the USB baseline and the comparative control. Production clock selection stays gated on power, thermal, and lifetime evidence. |
| D-030 | Committed | Variasynth is a four-Part melody machine, born to be sequenced and hyper-played. Its voices are defined by excitation and decay, and it is deliberately weak at pads, drones, and slow sweeps. That weakness is a positioning choice and not a defect to fix later. |
| D-031 | Committed | The standing deployment is stored in QSPI and executed from SRAM. Internal flash holds the pinned Daisy bootloader, which copies the application into SRAM and jumps to it. Recovery is ROM DFU to write the bootloader, then Daisy DFU to write the application. The application carries CRC attestation and not byte-for-byte readback, and the bootloader does not validate an application before jumping to it. |
| D-033 | Committed | PhaseFold is removed from the catalog. Phasine fills the synthetic-contrast role at a fraction of the cost, and recovery does not depend on PhaseFold. |
| D-034 | Committed | The initial catalog is complete: Modaline, Stringline, Phasine, and Glassine. Three physical engines span the excitation and resonance axes, with one synthetic contrast. |
| D-035 | Committed | Structure output level is calibrated at eight voices, never at one. It is checked for limiter engagement and heard before it is called settled. |
| D-036 | Committed | The QSPI-stored, SRAM-executed USB build is the feature-capacity baseline: new common Engine work must pass `make firmware-usb-boot-sram`. The 128 KiB direct image is a compatibility check, and overflowing it alone does not reject a feature. |
| D-039 | Committed | The instrument restores its last explicitly applied complete Performance after reset or power loss. Notes, sounding voices, and live gestures stay volatile. Apply is not acknowledged until the new state is durably committed and read back. Hardware acceptance is a separate gate. |
| D-040 | Committed | A Structure may run a linear internal loop below 48 kHz when fixed storage cannot hold it otherwise. The engine, every shared Block, and every Structure's output stay at 48 kHz, and the loop is rebuilt at 48 kHz with filtering, rate-boundary, and cost evidence. Accepted for Stringline's half-rate loop below G1 on host evidence; its sound and its load on hardware are unmeasured. |
