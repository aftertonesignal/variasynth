# Selective smoothing with a bounded cold-path merge — 2026-07-31

## Question

Can the bit-identical selective generic-smoothing design be accepted with its
stable fast path intact when the compiler represents the bounded moving block
as one cold path followed by one unconditional merge into the common DSP
continuation?

The predecessor experiment is
[`2026-07-31-selective-parameter-smoothing.md`](2026-07-31-selective-parameter-smoothing.md).
It is closed as rejected: its literal ban on every backward branch conflicted
with the only layout that passed host cost, while forcing a forward-only
layout regressed stable cost by 10.981%. This successor changes the static
proxy before source implementation; it does not reinterpret the predecessor.

## Identity and unchanged controls

- Base repository commit:
  `449a92a5d8ab35d8f926ac6660673846b6e29715`
- Device and running image remain Seed3 serial `200364500000` on read-back-
  verified analog image
  `884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3`
- Float render, DSP-probe, benchmark controls, mask design, overlapping-update
  rule, host thresholds, firmware variants, hardware fixtures, and layered
  acceptance rules are exactly those predeclared in the predecessor
- No firmware or test source difference remains in the worktree at this
  predeclaration

## Candidate and static control-flow rule

Implement the same fixed ten-bit mask without branch-probability annotations.
The stable path must test the shared smoothing counter once and continue
without executing mask dispatch. The moving path contains exactly ten fixed
bit tests and at most ten existing multiply/add smoother updates.

The compiler may place that bounded block after the stable body and use one
unconditional branch back to the common DSP continuation only when all of the
following are established from the exact analog ELF:

1. entry into the mask block is one conditional edge from the shared counter
   test;
2. each mask test skips forward over one fixed smoother update;
3. the only backward edge introduced by the mask block is an unconditional
   merge into code after the original counter test;
4. no path from that merge can return to the mask-block entry;
5. no mask-controlled retry, loop counter, indirect branch, call, division,
   memory allocation, or data-dependent iteration appears; and
6. the block executes at most once for each `PhaseFoldVoice::Process()` call.

This distinguishes a backward-address merge from a control-flow loop. Any
conditional backward edge or reachable cycle involving the mask block fails
the successor before hardware.

## Gates

All predecessor host and hardware gates remain binding. In particular:

- candidate WAV and DSP-probe hashes must remain exactly
  `6a5722d9…a6d6f` and `64d705ea…da3d`;
- the median-of-three eight-stable and moving-CC18 host medians may regress no
  more than 1%; moving CC17 must improve at least 5%;
- Release and ASan/UBSan tests, including overlapping generic movement, pass;
- all firmware variants fit and are hashed;
- stable, dense, isolated CC17, isolated CC18, and exact all-controller Seed3
  fixtures retain their separate dispositions; and
- any signal, lifecycle, deadline, handoff, enumeration, or final-zero
  failure rejects the device candidate.

The candidate is not a license to relax the 30% headroom target. Its code-level
fix and broad automation closure remain separate outcomes exactly as defined
in the predecessor.

## Results

The successor remained bit-identical: the WAV and DSP-probe hashes matched
their controls exactly. Release tests, the overlapping-update regression, and
ASan/UBSan passed.

The three host benchmark passes are recorded in
`artifacts/render-benchmark-selective-cold-path.txt`, SHA-256
`543642feb25e76d96cc2fb0b037b967fd28229f39cdbe0e49a91550bcf9bbf12`.
Their outer-run medians were:

| Fixture | Control | Candidate | Change | Gate |
| --- | ---: | ---: | ---: | --- |
| Eight stable voices | 149.333 ns/frame | 151.412 ns/frame | +1.392% | **Failed** |
| Eight voices, CC 17 moving | 166.777 ns/frame | 153.979 ns/frame | -7.674% | Passed |
| Eight voices, CC 18 moving | 152.918 ns/frame | 155.100 ns/frame | +1.427% | **Failed** |

One outer run showed broad host scheduling interference, but the
predeclaration chose the median of all three printed medians and did not
provide a post-result retry rule. Both 1% non-regression gates therefore fail
as written. Screening stopped before rebuilding an identifying successor
image or touching the Seed3.

## Disposition

Rejected before hardware. The source and test edits were fully reverted; the
board remains on read-back-verified image `884b8f81…44f3`.

The moving result again confirms that selective work is useful, but growing
the already hot `Process()` body makes the stable and filter-only controls too
sensitive to code layout. A new candidate must predeclare a bounded cold
helper that keeps mask dispatch out of the stable body. It may introduce only
one direct, fixed-cost call on the moving path, and must retain the same exact
signal and hardware gates.
