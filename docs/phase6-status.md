# Phase 6 (libcamera rkisp2 IPA) status and next steps

Updated 2026-11-28. Everything is local: no pushes, no PRs. Kernel repo branch
`rkisp2-isp30-unite-flag`, HEAD `cf2ce7b`. libcamera branch `rkisp2-isp30`,
tip `75d8fb25`.

## Pinned fork

`libcamera/source.conf` `FORK_SHA` is `75d8fb252b0524188f424a4ead81e53a22aed365`
(stage 7, bumped after validate7 p17d passed).

## Stage status

| Stage | State |
| --- | --- |
| 0-3b, 4 ColorProcessing, 5 YNR/CNR/SHARP, 6 RAWAE AE | accepted (stage 6: V7 parked) |
| 7 DRC / dehaze / 3DLUT | ACCEPTED (validate7 p17d PASS, 0 lockups) |
| 8 AF | not started (NEXT) |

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

## validate7 result

p17b (2026-11-28 17:39 PT): only V4 failed, triaged as a validator gate bug
(per-pixel noise swings about +-40% against a 1.2x margin), not stale hardware
state. No kernel Q6 `pre_configure` reset is needed.

p17c (validate7-20261128-185230): V4 dhz fixed by the tile-mean gate, but V4 drc
and V5 failed. Triage found the one-step linear gain match under-compensates
(pipeline is nonlinear), so "matched" was always about 15% bright and sat on the
+-15% gate, and the tile-SD gate was wrong at matched brightness. The V4/V5
validator fixes followed that triage (tooling, not in this repo).

p17d (validate7-20261128-190433, libcamera 75d8fb25): PASS, V1-V8, 0 lockups.
Stage 7 ACCEPTED. FORK_SHA bumped to 75d8fb25.

7e review (round2 `7e-tapstats-review.md`): the ~260 lines of `PHASE6_TAP_STATS`
code swept into `cf2ce7b` get verdict KEEP.

## Tooling not in this repo

`validate7.sh` and `tone7.py` (with `ae6.py`, `noise_metric.py`) live untracked
in `round2/phase6-validate/` outside any git repo, next to validate3b-validate6.
This repo has no matching location for the validators (only the phase6-tap and
decode tools under `tools/isp30-fixtures/phase6/`), so they were not copied.
Decide on a home (for example `tools/isp30-fixtures/phase6/validate/`) before
relying on them from a clone.

## NEXT-STEPS

1. Stage 8, AF.

## Parked

- Stage 4 +3 limited-range Y offset (flat-field check unrun).
- Stage 6 V7 bright-corner rerun.
- Redaction of `round2/board-test/ssh-session-tail.txt` (awaiting Peyton; it is
  outside the repos and never committed).
- VM cleanup: `/tmp/p6-claude` and `~/libcamera/build-p6`.
- Phase 5 HDR merge and LDCH stay parked.
