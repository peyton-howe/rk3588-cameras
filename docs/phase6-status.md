# Phase 6 (libcamera rkisp2 IPA) status and next steps

Updated 2026-11-30. Everything is local: no pushes, no PRs. Stage 8 was accepted
on kernel branch `rkisp2-isp30-unite-flag` (`cad91a7` FORK_SHA bump, `5998dbe` docs).
All later PDAF and defaults work is on `rkisp2-isp30-pdaf` in both repos (libcamera
branch `rkisp2-isp30-pdaf`, tip `cddc5ff8` refine at last report). FORK_SHA is
still `b9b41ce3`.

## Pinned fork

`libcamera/source.conf` `FORK_SHA` is `b9b41ce3ca6d32a057c430a60ef1bbacba4da2b4`
(stage 8, bumped after the p18m final runs passed).

## Stage status

| Stage | State |
| --- | --- |
| 0-3b, 4 ColorProcessing, 5 YNR/CNR/SHARP, 6 RAWAE AE | accepted (stage 6: V7 parked) |
| 7 DRC / dehaze / 3DLUT | ACCEPTED (validate7 p17d PASS, 0 lockups) |
| 8 contrast AF | ACCEPTED (p18m: R2 and validate7 final runs PASS) |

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

## Stage 8 commits (contrast AF)

| Repo | Commit | What |
| --- | --- | --- |
| rk3588-cameras | `c91813b` | `rkaiq-iq-to-yaml --af` emits the Af measure register values |
| rk3588-cameras | `000a0c9` | phase6-tap logs the RAWAF stats line |
| rk3588-cameras | `f1b6e1e` | overlays: imx708 enables the module's DW9817 VCM, linked with lens-focus |
| rk3588-cameras | `267310e` | dkms: `dw9817-vcm` driver |
| rk3588-cameras | `5b87656` | dw9817: in-stream focus moves written at once, ramp only on a work item |
| rk3588-cameras | `06487a3`, `e246b90` | temporary `rawaf_grid` param and ISR timing; `rawaf_grid=N` really skips the grid RAM reads |
| rk3588-cameras | `4578de7` | rkisp2: read the RAWAF grid only on the frames the params ask for |
| libcamera | `bd8cd8cc` | rkisp2: plumb the focus lens |
| libcamera | `f70308dd` | rkisp2: Af measurement and manual lens control |
| libcamera | `3e8e2b86` | rkisp2: af: auto and continuous focus |
| libcamera | `169461af` | rkisp2: data: imx708: Af tuning section |
| libcamera | `1aff37c4` | rkisp2: af: ask for the RAWAF grid only when a measure is wanted |
| libcamera | `b9b41ce3` | rkisp2: af: ask for the grid only on scan measure frames (tip) |
| libcamera (cross-stage) | `d7e1b89b` | libipa: agc: derive the maximum exposure from the VBLANK maximum |

`d7e1b89b` fixes the exposure-ceiling limit for every stage; validate7 was
re-passed on it (p18m, V1-V9). The notes behind this are in round2:
`stage8-impl-notes.md`, `8k-impl-notes.md`, `rawaf-grid-param-notes.md`,
`rawaf-grid-on-request-notes.md`, `dw9817-async-notes.md`.

Validators (`validate8.sh`, `af8.py`, in `tools/isp30-fixtures/phase6/validate/`),
commits `8799846`, `f4f78e3`, `c5380f5`, `fe9bd07`, `cec8e28`, `93de48a`,
`294f71d`, `9551c6c`, `7bed5b7`: R1/R2 rounds; V3 t-gap and thr0 grid gates;
V4 forward settle scan; V5 FocusFoM sweep and scene guard; V6/V7 run on the
shipped yaml with their own sweep reference and a position gate relative to the
same run's FoM sweep; V9 A/B/A with sensor-control identity and drift-widened
tolerances; changed blocks masked for fan LEDs.

## Stage 8 result

Final runs on p18m (libcamera `b9b41ce3`): R2 PASS (V5-V9; V8 199.8 vs 200.1 fps,
frameloss 0), validate7 PASS (V1-V9). R1 passed earlier (R1e, V9 later PASS).

Caveats: V7 distance-change part is soft and was not run (`MOVE_RUN=1`); scene
notes (fan LEDs, daylight blocked, camera facing away) affect the V9 image
gates; the RAWAF grid is read only on settled frames, so FocusFoM exists only
on those frames.

## Board state

ROCK 5B+: libcamera p18m `0.8.0+rk3588.6632.gb9b41ce3-1~stonking`; DKMS p18l
(`dw9817-vcm` srcversion `A585828588C290EC1685000`, `rockchip_isp2`
`4CF73D5253DBDF97794951D`, rawaf grid on request); overlays include the VCM
(lens `4-000c`). IRQ numbers change between boots; the install helper
discovers and pins them.

## validate7 result

p17b (2026-11-28 17:39 PT): only V4 failed, triaged as a validator gate bug
(per-pixel noise swings about +-40% against a 1.2x margin), not stale hardware
state. No kernel Q6 `pre_configure` reset is needed.

p17c (validate7-20261128-185230): V4 dhz fixed by the tile-mean gate, but V4 drc
and V5 failed. Triage found the one-step linear gain match under-compensates
(pipeline is nonlinear), so "matched" was always about 15% bright and sat on the
+-15% gate, and the tile-SD gate was wrong at matched brightness. The V4/V5
validator fixes followed that triage (tooling, now in `tools/isp30-fixtures/phase6/validate/`).

p17d (validate7-20261128-190433, libcamera 75d8fb25): PASS, V1-V8, 0 lockups.
Stage 7 ACCEPTED. FORK_SHA bumped to 75d8fb25.

7e review (round2 `7e-tapstats-review.md`): the ~260 lines of `PHASE6_TAP_STATS`
code swept into `cf2ce7b` get verdict KEEP.

## Tooling

The phase 6 board validators (`validate23.sh`, `validate3b.sh`, `validate4`-`validate7.sh`,
`motion-pass.sh`) and their analysers (`tone7.py`, `ae6.py`, `noise*.py`,
`noise_metric.py`) are in `tools/isp30-fixtures/phase6/validate/`. `validate7.sh`
reads variant YAMLs from `VAR_DIR` (default `../stage7-variants`, not in this repo;
set `VAR_DIR` to the variants directory).

## Since stage 8 (Nov 29-30; details in round2/ files)

- PDAF: kernel K1 `ed2f9cb`, K2 `18e904b`; libcamera L1-L3 plus fixes through
  `cddc5ff8` (refine). R1 and R2 functional PASS (`pdaf-r1d.md`, `pdaf-r2d.md`).
  Speed analysis: `pdaf-speed-analysis.md`; design notes `pdaf-impl-notes.md`.
- CSI lane-1 bit errors at 1002 MHz found (`blacklines-investigation.md`). The link
  now runs 750 MHz: 172 fps binned, 45 fps full. A faster cable is pending; V8
  gates are held until then. Block audit at 750: `hw-audit-750.md`.
- DPCC re-enabled and retuned to the rkaiq IQ set1 (libcamera `3002f5ae`; hf 0.969
  PASS). FCQueue stats-ahead fix `55b66119`.
- GOAL (Peyton, Nov 30): verify every HW block works, not best tuning. Validator
  change `472eeec`: gates test function, quality metrics are info.
- rkaiq defaults for GIC/BNR/LSC/CCM/AWB/gamma (libcamera `2b3d763f`, not
  board-tested); `rkaiq-iq-to-yaml.py --defaults` is `653358d`.
- Validators: validate10 `76b7436`, presweep `a0c981f`. Coverage map:
  `hw-block-coverage.md`.

## Functional verification (Dec 1, 750 MHz)

- Board: libcamera `4f1de568` (GOC fix) on top of `1f4a529a`/`2b3d763f`; link 750 MHz.
- Functional verification is COMPLETE at 750 MHz except the parked blocks. Final map
  (`hw-block-coverage.md`): 53 VERIFIED-750 + CAC VERIFIED + HDRMGE VERIFIED-DRIVER (Dec 9), 3 PARKED (LDCH, LDCH
  mesh DMA, unite), 1 NOT SUPPORTED (SP: the pipeline opens mainpath only), 1 NOT
  COVERED (CSI link counters).
- Evidence: `lastgaps.md` (BLS stats, CROP, SP, AE_LITE), `thr750.md` (3DNR throughput,
  full-res BAY3D DMA), `sweep-750*.md`, `gic-rerun2.md`.
- Validator fixes (`98e3865`): thr750 gates rawrd_frameloss on in-stream sequence gaps;
  AE_LITE settle window is the last 10 frames up to frame 120, +-10 %.
- Known issues: libcamera ~130 ms stall early in a 172 fps 3DNR-Fast stream
  (`lastgaps-thr-triage.md`); idle hang after the PDAF P1 run (unexplained);
  CSI payload errors have no HW counter; 1002 MHz needs a better cable.

## NEXT-STEPS

1. New cable, then 1002 MHz re-baseline (V8 200 fps, 3DNR throughput gates).
2. libcamera early-stream stall investigation.
3. FORK_SHA bump and branch cleanup (Peyton: later).
4. Parked items below.

## Parked

- Stage 4 +3 limited-range Y offset (flat-field check unrun).
- Stage 6 V7 bright-corner rerun.
- Redaction of `round2/board-test/ssh-session-tail.txt` (awaiting Peyton; it is
  outside the repos and never committed).
- VM cleanup: `/tmp/p6-claude` and `~/libcamera/build-p6`.
- Phase 5 HDR merge is now VERIFIED-DRIVER and CAC VERIFIED (Dec 9). LDCH stays parked. LDCH is PARKED (not VERDICT-verified): first LDCH
  frame stalls rawrd with LDCH_STS MAP_ERR and the mesh fetch never completes; the vendor
  kernel is also stuck at frame 0; all register differences ruled out (ldch-rootcause5.md,
  ldch-base10-board.md, ldch-acqh-board.md, ldch-fetch.md); needs a working reference
  (BSP/sensor where LDCH runs).

## Dec 9 PT update

- Dec 9 PT: HDR PASS (hdr-rc aeed5bb, board6); CAC PASS in kernel+libcamera; LDCH parked. Branch hdr-rc is local, not merged; libcamera does not use x2 yet. Install helper (rawrd_hdr_x2 allowlist, round2-run-hdr, hdr fixtures) is activated on the board. NEXT: decide whether to merge hdr-rc into rkisp2-isp30-pdaf; AE stage 6/7; 1002 MHz re-baseline (cable); libcamera early-stream stall; FORK_SHA bump.

- Dec 12 PT: RAWAWB libcamera enablement PASS (opt-in `source: rawawb`, libcamera e919e190, tools c8ff34d; CT sweep owed). AE-on start stall not reproduced in 500 starts (not proven fixed).

- Dec 13 PT: merged-tip regression PASS (hdr-rc merged, DKMS 388EE467: CAC, HDR x2, default cam). libcamera early-stream stall FIXED (stall-fix fadc9520; board A/B baseline 2/30 stalls, fixed 0/60, frameloss +0). thr750.sh not yet re-run on the fixed libcamera.

- Dec 13 PT: RAWAWB CT sweep PASS warm+cool (awb_meas vs rawawb CT within 3.1%, stats 60/60, counters +0); thr750.sh PASS on the fixed libcamera (one 70 ms INFO stall in bin_hq run 1, no frameloss). RAWAWB libcamera enablement now fully verified. Open: V7 metering gate (bright-corner scene), 1002 MHz re-baseline (cable), FORK_SHA bump + branch cleanup, optional IMX415 DOL HDR, Unite; LDCH parked.
- Dec 13 PT: V7 metering-mode EG-ratio gate DEFERRED by Peyton (algorithm/tuning check, needs a bright-corner scene; HW paths verified). Supersedes the V7 open item above.

- Dec 14 PT: 1002 MHz re-baseline on the new cable PASS (binned ~200 fps, full 50 fps, 3DNR ratios 1.00, frameloss +0, raw clean with 0 dashes/singletons). Link set by overlays.conf. FORK_SHA fadc95204c51. Optional: re-sweep blocks at 1002 MHz.

- Dec 15 PT: dual-ISP works (imx708 ISP0 + imx415 ISP1), full+full 300 frames no loss, aggregate 1105.7 MPix/s (sensor-bound, 50.0 + 60.0 fps); single-ISP ceiling ~687 MPix/s is core-clock-bound (702 MHz; 60 fps full res would need ~750 MHz, opt-in isp-bw knobs not merged). dual-stop-fix (ISP still reading a returned raw buffer, IOMMU fault on stop) merged into rkisp2-isp30-pdaf, PASS on board (DKMS 57470EA9). Open: pure two-ISP ceiling, long dual soak.

- Dec 15 PT: dual-ISP throughput ceiling (memory-fed ispthr, ISP0 + ISP1, two independent cameras, not Unite): full-res 4608x2592 all blocks 665.4 + 667.1 = 1332 MPix/s (97% of 2 x 687), 1292 MPix/s with 3DNR-HQ; linear scaling, no loss/watchdog/IOMMU fault/hang. DDR headroom not measured (clk/DDR readouts need root).

- Dec 14 PT: libcamera per-ISP throughput cap 640 MPix/s (pipelines.rkisp2.max_pixel_rate_mpix, default 640, 0 disables; previously a 600 MP/s floor). Branch mpix-cap eb9692a7, deb 6654.geb9692a7 installed; board PASS: full-res 100 fps request clamps to 53.6 fps, no frameloss, dual camera ok. Not yet merged into the libcamera integration branch; FORK_SHA still fadc95204c51.

- Dec 14-15 PT summary (release prep): libcamera per-ISP cap 640 MPix/s is now merged into the libcamera integration branch (eb9692a7, FORK_SHA bumped, kernel 8504254); dual-stop-fix merged (DKMS 57470EA9); RAWAWB opt-in verified; early-stream stall fixed (fadc9520); link 1002 MHz (binned ~200 fps, full 50 fps); dual-ISP ceiling 1332 MPix/s. New dev tool tools/rkcam-view.py (MJPEG viewer over libcamera Python: threaded encode, pinned fps, AF options, stats bar; full-res serves ~12.5 fps because the dmabuf mapping is uncached). Not in the release: isp-bw overclock knobs (a8b7fd8), cached dma-heap buffers (cached-bufs, untested), hdr-sensor, ldch-*. Known: `Unsupported stats block type: 12` is a harmless once-per-start log line; an apt upgrade of a same-version DKMS from the public repo replaced our build, so the release needs a higher DKMS/overlays version.
