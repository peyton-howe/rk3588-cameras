# Phase 6 (libcamera rkisp2 IPA) status and next steps

Updated 2026-11-28. Everything is local: no pushes, no PRs. Kernel repo branch
`rkisp2-isp30-unite-flag`, HEAD `cf2ce7b`. libcamera branch `rkisp2-isp30`,
tip `75d8fb25`.

## Pinned fork

`libcamera/source.conf` `FORK_SHA` is still `0db1250fe38d5f106b4cb738d94601601bf76643`
(stage 6, RAWAE3 AE). It has NOT been bumped for stage 7.

## Stage status

| Stage | State |
| --- | --- |
| 0-3b, 4 ColorProcessing, 5 YNR/CNR/SHARP, 6 RAWAE AE | accepted (stage 6: V7 parked) |
| 7 DRC / dehaze / 3DLUT | implemented, installed on the ROCK 5B+, validate7 not yet passing (see V4 below) |
| 8 AF | not started |

## Stage 7 commits

| Slice | Repo | Commit | What |
| --- | --- | --- | --- |
| 7a | rk3588-cameras | `a80af65` | `rkaiq-iq-to-yaml.py --tone` rows |
| 7a | libcamera | `724513fd` | imx708.yaml Drc / Dehaze / Lut3d sections |
| 7b | libcamera | `c82ddc5a` | Drc algorithm |
| 7c | libcamera | `40429b6b` | Dehaze algorithm |
| 7d | libcamera | `7ec385c9` | Lut3d algorithm |
| 7e | rk3588-cameras | `cf2ce7b` | phase6-tap DHAZ stats line (also see the review item below) |
| 7f | none | none | `validate7.sh` + `tone7.py`, not in any repo (see below) |
| fix | libcamera | `a6dc12bd` | drc, dehaze: do not require register keys when disabled |
| fix | libcamera | `75d8fb25` | drc: key the iir_weight ramp on blocks sent |

`724513fd` must not be built alone: imx708.yaml names algorithms that only
exist from `7ec385c9`. The IPA test suite is 18/18 at `75d8fb25`.

## Board state

ROCK 5B+ runs the p17 libcamera deb, `0.8.0+rk3588.6625.g75d8fb25-1~stonking`.
DKMS srcversion is unchanged (5FBE35A1E55A443ACF50ADD). No reboot since
2026-11-27 14:36 PT.

## validate7 result (p17b, 2026-11-28 17:39 PT, validate7-20261128-173937)

Only V4 fails (V4 drc and V4 dhz). V1-V3 and V5-V9 PASS, 0 lockups. Triage
(round2 `phase6-stage7-triage.md`, "V4 (p17b)"): a validator gate bug, not
stale hardware state. The per-pixel mean abs diff between two noisy runs moves
about +-40% between rounds on the same binary, and the gate margin is 1.2x. No
kernel Q6 `pre_configure` reset is needed on this evidence. The dhz pair also
cannot test the stale-state case, because the streams before it already had
dehaze on.

## Tooling not in this repo

`validate7.sh` and `tone7.py` (with `ae6.py`, `noise_metric.py`) live untracked
in `round2/phase6-validate/` outside any git repo, next to validate3b-validate6.
This repo has no matching location for the validators (only the phase6-tap and
decode tools under `tools/isp30-fixtures/phase6/`), so they were not copied.
Decide on a home (for example `tools/isp30-fixtures/phase6/validate/`) before
relying on them from a clone.

## NEXT-STEPS (in order)

1. Fix the V4 validator gate per the triage. In `tone7.py` `fresh()`, add
   per-frame tile means (16x16 tiles of the 4x subsample). Gate: the MAD of tile
   means at frames k and k+1 must be <= max(1.2x base, base + 1 code). Keep the
   pixel MAD as info. Add a selftest case. Run `fresh_pair dhz` straight after a
   stream with dehaze off (off.yaml, or a one-off dehaze-off yaml), so dhz1 is
   off-to-on and dhz2 is on-to-on, as the drc pair already is.
2. Rerun validate7 on the board (no new deb needed).
3. Bump `FORK_SHA` in `libcamera/source.conf` to the passing libcamera SHA
   (currently expected `75d8fb25`) and commit it.
4. Review the extra code in `cf2ce7b` (7e): the commit swept in about 260 lines
   of `PHASE6_TAP_STATS` code (stage 6 stats logging) that had only existed in
   an uncommitted working copy. Keep, split or drop it.
5. Stage 8, AF.

## Parked

- Stage 4 +3 limited-range Y offset (flat-field check unrun).
- Stage 6 V7 bright-corner rerun.
- Redaction of `round2/board-test/ssh-session-tail.txt` (awaiting Peyton; it is
  outside the repos and never committed).
- VM cleanup: `/tmp/p6-claude` and `~/libcamera/build-p6`.
- Phase 5 HDR merge and LDCH stay parked.
