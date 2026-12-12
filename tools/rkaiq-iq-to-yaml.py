#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""rkaiq IQ (ynr_v3, cnr_v2, sharp_v4) -> register-domain yaml rows for the
rkisp2 libcamera IPA (LumaNoiseReduction, ChromaNoiseReduction, Sharpen).

Offline tool, not shipped in the module. Run with `python3 -I`.

It ports, in this file only, rkaiq's
  ynr_select_params_by_ISO_V3 + ynr_fix_transfer_V3   (algos/aynr3/rk_aiq_aynr_algo_ynr_v3.cpp)
  cnr_select_params_by_ISO_V2 + cnr_fix_transfer_V2   (algos/acnr2/rk_aiq_acnr_algo_cnr_v2.cpp)
  sharp_select_params_by_ISO_V4 + sharp_fix_transfer_V4 (algos/asharp4/rk_aiq_asharp_algo_sharp_v4.cpp)
plus the *_init_params_json_* copies from the CalibDbV2 structs, with IEEE
float32 arithmetic emulated op by op so the result matches the C build.

Output rows are register values keyed by sensor gain with rkaiq's own
mapping ISO = again x dgain x 50, i.e. gain = ISO / 50, for the IQ rows
gain 1 .. 256 (ISO 50 .. 12800). The IPA reads the sensor gain directly and
holds the first/last row outside that range.
Field names are the rkisp2-config.h struct members in camelCase. The
frame-size fields (rnr_center_h/v, rnr_max_r, local_gainscale,
frame_full_size) are not stored: the IPA computes them in configure().

A midpoint check compares, for every row pair, the IPA's register-space
interpolation at the geometric-mean gain against rkaiq's own select +
fix_transfer at that gain. A pair whose worst field is off by more than
max(2 LSB, 2% of the field's range) gets the midpoint row added. For SHARP
pbf/bf sigma_inv (and their shifts) the IPA rule is the renormalised
sigma-domain lerp (see ipa_lerp), which is what the check uses.

--full-kernels (default off) emits the SHARP pbf/bf/gaus kernels from the
IQ's static kernel_para coefficient arrays (rkaiq's kernel_sigma_enable 0
path) instead of rkaiq's actual output for this IQ (kernel_sigma_enable 1
with all sigmas 0 -> NaN -> centre tap only). It is not rkaiq-exact.

--ae (stage 6) instead reads ae_calib and writes ae_weights.yaml, the Agc
AeMeteringMode snippet: Matrix (all 1, first, so it stays the default),
CentreWeighted (CommCtrl.AecGridWeight, 15x15 as is) and Spot (the 5x5
centre cell upsampled: the centre 3x3 of 15x15). These are the
controls::AeMeteringMode names (the rkisp2 Agc also takes the old
Metering* names, with a warning). The
IPA also accepts 25-entry vectors and upsamples each 5x5 cell to its 3x3
block. LinearAeCtrl.DySetpoint and Route are printed (and written to
agc-info.txt) for reference only; they are not put in any yaml. Route gains
are total gains (GainDot x IspDGainDot); ISO appears nowhere in ae_calib, so
the ISO = gain x 50 mapping above is not involved.

--tone (stage 7) instead reads adrc_calib_V2 (DRC v11), adehaze_calib_v30
(dehaze v11_duo) and lut3d_calib (3DLUT v1) and writes the Drc, Dehaze and
Lut3d snippets as register values: drc.yaml (IQ: enable false), drc-on.yaml
(opt-in, DrcGain = --drc-gain, default 2.0), dehaze.yaml (IQ switches: the
module on as a pass-through), dehaze-on.yaml (opt-in, dcEn 1),
lut3d-identity.yaml (the default), lut3d-iq-look.yaml (opt-in, the ALut3D
"Normal" table), lut3d-rbswap.yaml (validation only) and tone-info.txt.
Every IQ table of the three is keyed by EnvLv; a row that is not flat is
refused unless --envlv X gives rkaiq's interpolation point. An IQ without one
of the three sections is refused. MLut3D is never imported.

--af (stage 8) instead reads af_v30.TuningPara.meascfg_tbl[0] and writes af.yaml,
the Af `measure:` register values (struct rkisp2_params_af, camelCase; the
windows are the IPA's): gamma, afmThres, h/v_fv_thresh, highlit_thresh, the
H1/H2 IIR (2 x 6), V1 IIR 9, V2 IIR 3, V1/V2 FIR 3, the LDG curves (lumth,
gain, gslp), ldgEn and v1FirSel from the IQ, plus the constants of the phase 3
fixture (rawafSel 0, numAfmWin 2, gamma/gaus/hiir/viir/accu8bit on, shifts) and
aeMode 0 (AF-AE would steal RAWAE3 from Agc). --af-variant demo writes
af-demo.yaml instead: the p3_af() values (Rockchip's rkisp_demo AF filters),
the board-PASS fallback. The lens map, ranges and speeds are not in the IQ.

Usage:
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --out DIR [--full-kernels]
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --dump-fix 70,400,1131
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --out DIR --ae [--max-again 16]
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --out DIR --tone [--drc-gain 2] [--envlv X]
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --out DIR --af [--af-variant iq|demo]
  python3 -I tools/rkaiq-iq-to-yaml.py --selftest [--ae]
  python3 -I tools/rkaiq-iq-to-yaml.py --selftest --af [--iq IQ.json]
  python3 -I tools/rkaiq-iq-to-yaml.py --selftest --tone [--iq IQ.json --golden DIR]
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --out DIR --defaults
  python3 -I tools/rkaiq-iq-to-yaml.py --selftest --defaults [--iq IQ.json]

--defaults writes the rkaiq IQ defaults of the blocks that had fixture or
non-rkaiq values: gic.yaml (agic v2 registers), bnr.yaml (bayer2dnr v2 +
bayertnr v2 register rows by gain), lsc.yaml (lsc_v2 tables per illuminant),
ccm.yaml (ccm_calib matrices), awb.yaml (wb_v21 colourGains) and goc.yaml
(agamma 49-point curve). See DEF_ILL_CT for the illuminant colour temperatures.
"""

import argparse
import hashlib
import json
import math
import os
import re
import struct
import sys

# ---------------------------------------------------------------------------
# C float32 / int emulation
# ---------------------------------------------------------------------------


def f32(x):
    """Round a Python float (double) to IEEE binary32, as a C float store."""
    if x != x or x in (math.inf, -math.inf):
        return x
    try:
        return struct.unpack('<f', struct.pack('<f', x))[0]
    except OverflowError:
        return math.inf if x > 0 else -math.inf


def fdiv(a, b):
    """IEEE division (Python raises on /0)."""
    if b == 0:
        if a != a or a == 0:
            return math.nan
        neg = (a < 0) != (math.copysign(1.0, b) < 0)
        return -math.inf if neg else math.inf
    return a / b


def ci(x):
    """C (int) conversion of a float/double, AArch64 FCVTZS semantics:
    truncate toward zero, saturate, NaN -> 0 (x86 gives INT_MIN for NaN;
    every NaN use below is clipped at 0, so both give the same register)."""
    if x != x:
        return 0
    if x >= 2147483647:
        return 2147483647
    if x <= -2147483648:
        return -2147483648
    return int(x)


def i16(v):
    v &= 0xffff
    return v - 0x10000 if v & 0x8000 else v


def clip(v, lo, hi):
    return lo if v < lo else (hi if v > hi else v)


def ROUND_F(x):
    # rk_aiq_comm.h: (int)(((float)x)+(((x) > 0) ? 0.5 : (-0.5))), double add
    return ci(f32(x) + (0.5 if x > 0 else -0.5))


def FLOOR(a):
    # rk_aiq_comm.h: (int)( ((double)(a) < (int)(a)) ? (int)((a)-1) : (int)(a) )
    t = ci(a)
    return ci(f32(a - 1)) if a < t else t


def logf(x):
    return f32(math.log(x)) if x > 0 else (-math.inf if x == 0 else math.nan)


def expf(x):
    try:
        return f32(math.exp(x))
    except OverflowError:
        return math.inf


def lerpf(ratio, lo, hi):
    """ratio * (hi - lo) + lo, all float."""
    return f32(f32(ratio * f32(hi - lo)) + lo)


# ---------------------------------------------------------------------------
# IQ access and Setting choice
# ---------------------------------------------------------------------------

SETTING_NOTE = (
    "LSNR. rkaiq passes curExp->CISFeature.SNR to each module's\n"
    "ConfigSettingParam (snr 0 = LSNR, 1 = HSNR; Aynr/Acnr/Asharp_ConfigSettingParam).\n"
    "Init seeds YNR/CNR with 1 (HSNR) but the first Process() re-configures as\n"
    "soon as the exposure's SNR differs. SNR comes from the sensor nr_switch\n"
    "(RKMODULE_GET_NR_SWITCH_THRESHOLD, hwi/SensorHw.cpp:523) or else from\n"
    "dcg_mode > 0 (uAPI2/rk_aiq_user_api2_custom_ae.c:439). The imx708 driver\n"
    "has no nr_switch ioctl and the IQ disables DCG (CISDcgSet.Linear.support_en 0),\n"
    "so SNR = 0 -> LSNR (Setting[0]). In this IQ LSNR and HSNR differ only in\n"
    "sharp_v4 hf_clip.")


def scene(iq):
    return iq['main_scene'][0]['sub_scene'][0]['scene_isp30']


def setting_idx(settings, name):
    # *_get_setting_by_name_json_*: strncmp(name, SNR_Mode, strlen(name)), else 0
    for i, s in enumerate(settings):
        if s['SNR_Mode'][:len(name)] == name:
            return i
    return 0


MAX_ISO = 13   # CALIBDB_MAX_ISO_LEVEL

# ---------------------------------------------------------------------------
# YNR v3
# ---------------------------------------------------------------------------


def ynr_init(db, snr):
    tidx = setting_idx(db['TuningPara']['Setting'], snr)
    setting_idx(db['CalibPara']['Setting'], snr)  # calib_idx, unused by rkaiq
    # rkaiq bug kept: CalibPara.Setting is indexed with tuning_idx.
    cal = db['CalibPara']['Setting'][tidx]['Calib_ISO']
    tun = db['TuningPara']['Setting'][tidx]['Tuning_ISO']
    use_point = bool(db['CalibPara']['sigma_use_point'])
    p = {'enable': int(db['TuningPara']['enable']), 'iso': [0.0] * MAX_ISO,
         'rows': [dict() for _ in range(MAX_ISO)]}
    for j, c in enumerate(cal[:MAX_ISO]):
        r = p['rows'][j]
        p['iso'][j] = f32(c['iso'])
        sig, lp = [], []
        for i in range(17):
            if use_point:
                sig.append(f32(c['sigma'][i]))
                lp.append(i16(int(c['lumaPoint'][i])))
                continue
            ave1 = 4096.0 if i == 16 else float(i * 256)
            lpi = i16(ci(ave1)) >> 2            # bit_calib 12 - YNR_V3_SIGMA_BITS 10
            ave2 = f32(ave1 * ave1)
            ave3 = f32(ave2 * ave1)
            ave4 = f32(ave3 * ave1)
            sc = [float(x) for x in c['sigma_curve']]   # double
            s = f32(sc[0] * ave4 + sc[1] * ave3 + sc[2] * ave2 + sc[3] * ave1 + sc[4])
            if s < 0:
                s = 0.0
            sig.append(s)
            lp.append(lpi)
        r['sigma'], r['lumaPoint'] = sig, lp
        r['lci'], r['hci'] = f32(c['ynr_lci']), f32(c['ynr_hci'])
    F = ['low_bf1', 'low_bf2', 'low_thred_adj', 'low_peak_supress', 'low_edge_adj_thresh',
         'low_lbf_weight_thresh', 'low_center_weight', 'low_dist_adj', 'low_weight',
         'low_filt1_strength', 'low_filt2_strength', 'low_bi_weight', 'base_filter_weight1',
         'base_filter_weight2', 'base_filter_weight3', 'high_thred_adj', 'high_weight',
         'hi_min_adj', 'hi_edge_thed', 'ynr_global_gain_alpha', 'ynr_global_gain',
         'ynr_adjust_thresh', 'ynr_adjust_scale']
    B = ['ynr_bft3x3_bypass', 'ynr_lbft5x5_bypass', 'ynr_lgft3x3_bypass',
         'ynr_flt1x1_bypass', 'ynr_sft5x5_bypass']
    for j, t in enumerate(tun[:MAX_ISO]):
        r = p['rows'][j]
        r['rnr_strength'] = [f32(x) for x in t['rnr_strength']]
        for k in ('lo_lumaPoint', 'lo_ratio', 'hi_lumaPoint', 'hi_ratio'):
            r[k] = [f32(x) for x in t['lumaPara'][k]]
        for k in B:
            r[k] = ci(f32(t[k]))                  # float -> int
        for k in F:
            r[k] = f32(t[k])
        r['high_direction_weight'] = [f32(x) for x in t['high_direction_weight']]
    return p


def ynr_select(p, iso):
    piso, R = p['iso'], p['rows']
    N = MAX_ISO
    cur = 0
    for idx in range(N):
        if iso < piso[idx]:
            if idx == 0:
                cur = 0
            else:
                d1 = ci(iso - piso[idx - 1])
                d2 = ci(piso[idx] - iso)
                cur = idx if d1 > d2 else idx - 1
            break
    else:
        cur = N - 1
    t = R[cur]
    s = {'enable': p['enable']}
    for k in ('ynr_bft3x3_bypass', 'ynr_lbft5x5_bypass', 'ynr_lgft3x3_bypass',
              'ynr_flt1x1_bypass', 'ynr_sft5x5_bypass'):
        s[k] = t[k]
    ratio, lo, hi = 0.0, None, None
    for i in range(N - 1):
        lI, hI = ci(piso[i]), ci(piso[i + 1])
        if lI <= iso <= hI:
            ratio = f32(float(iso - lI) / float(hI - lI))
            lo, hi = R[i], R[i + 1]
            break
    if iso < piso[0]:
        ratio, lo, hi = 0.0, R[0], R[1]
    if iso > piso[N - 1]:
        ratio, lo, hi = 1.0, R[N - 2], R[N - 1]
    L = lambda k: lerpf(ratio, lo[k], hi[k])
    for k in ('ynr_global_gain_alpha', 'ynr_global_gain', 'ynr_adjust_thresh',
              'ynr_adjust_scale', 'lci', 'hci', 'low_bf1', 'low_bf2', 'low_thred_adj',
              'low_peak_supress', 'low_edge_adj_thresh', 'low_lbf_weight_thresh',
              'low_center_weight', 'low_dist_adj', 'low_weight', 'low_filt1_strength',
              'low_filt2_strength', 'low_bi_weight', 'base_filter_weight1',
              'base_filter_weight2', 'base_filter_weight3', 'high_thred_adj',
              'high_weight', 'hi_min_adj', 'hi_edge_thed'):
        s[k] = L(k)
    s['rnr_strength'] = [lerpf(ratio, lo['rnr_strength'][i], hi['rnr_strength'][i]) for i in range(17)]
    s['sigma'] = [lerpf(ratio, lo['sigma'][i], hi['sigma'][i]) for i in range(17)]
    # (short)(ratio * (short - short) + short)
    s['lumaPoint'] = [i16(ci(f32(f32(ratio * float(hi['lumaPoint'][i] - lo['lumaPoint'][i]))
                                 + lo['lumaPoint'][i]))) for i in range(17)]
    for k in ('lo_lumaPoint', 'lo_ratio', 'hi_lumaPoint', 'hi_ratio'):
        s[k] = [lerpf(ratio, lo[k][i], hi[k][i]) for i in range(6)]
    s['lo_lumaPoint'] = [f32(x * 4) for x in s['lo_lumaPoint']]
    s['hi_lumaPoint'] = [f32(x * 4) for x in s['hi_lumaPoint']]
    s['high_direction_weight'] = [lerpf(ratio, lo['high_direction_weight'][i],
                                        hi['high_direction_weight'][i]) for i in range(8)]
    return s


def ynr_fix(s, fS=1.0, width=0, height=0):
    fS = f32(fS)
    if fS <= 0:
        fS = f32(0.000001)
    x = {}
    x['ynr_rnr_en'] = 1
    x['ynr_gate_dis'] = 0
    x['ynr_thumb_mix_cur_en'] = 0
    x['ynr_global_gain_alpha'] = clip(ci(f32(s['ynr_global_gain_alpha'] * 8)), 0, 8)
    x['ynr_global_gain'] = clip(ci(f32(s['ynr_global_gain'] * 16)), 0, 1023)
    x['ynr_flt1x1_bypass_sel'] = 0
    for k in ('sft5x5', 'flt1x1', 'lgft3x3', 'lbft5x5', 'bft3x3'):
        x['ynr_%s_bypass' % k] = s['ynr_%s_bypass' % k] & 0xff
    x['ynr_en'] = s['enable'] & 0xff
    # frame-size fields (not emitted to yaml; kept for the golden diff)
    rows, cols = height, width
    if rows or cols:
        r_sq_inv = f32(16.0 / f32(cols * cols + rows * rows))
        bits = struct.unpack('<I', struct.pack('<f', r_sq_inv))[0]
        EE = -(((bits >> 23) & 0xff) - 127 + 1)
        MM = bits & 0x7fffff
        tmp2 = f32(f32(f32(MM / float(1 << 23)) + 1) / 2)
        MM = ci(256 * tmp2 + 0.5)
        x['ynr_rnr_max_r'] = clip((MM << 5) + EE, 0, 0x3fff)
    else:
        x['ynr_rnr_max_r'] = None
    x['ynr_local_gainscale'] = clip(128, 0, 0x80)
    x['ynr_rnr_center_coorv'] = rows // 2
    x['ynr_rnr_center_coorh'] = cols // 2
    x['ynr_localgain_adj'] = clip(ci(f32(s['ynr_adjust_scale'] * 16)), 0, 0xff)
    x['ynr_localgain_adj_thresh'] = clip(ci(f32(s['ynr_adjust_thresh'] * 16)), 0, 0x3ff)
    inv = lambda v: clip(ci(f32(f32(fdiv(f32(fdiv(1.0, v)), fS)) * 512)), 0, 0x3fff)
    x['ynr_low_bf_inv'] = [inv(s['low_bf1']), inv(s['low_bf2'])]
    x['ynr_low_peak_supress'] = clip(ci(f32(s['low_peak_supress'] * 128)), 0, 0x80)
    x['ynr_low_thred_adj'] = clip(ci(f32(f32(s['low_thred_adj'] * fS) * 64)), 0, 0x7ff)
    x['ynr_low_dist_adj'] = clip(ci(f32(s['low_dist_adj'] * 4)), 0, 0x1ff)
    x['ynr_low_edge_adj_thresh'] = clip(ci(s['low_edge_adj_thresh']), 0, 0x3ff)
    x['ynr_low_bi_weight'] = clip(ci(f32(s['low_bi_weight'] * 128)), 0, 0x80)
    x['ynr_low_weight'] = clip(ci(f32(s['low_weight'] * 128)), 0, 0x80)
    x['ynr_low_center_weight'] = clip(ci(f32(s['low_center_weight'] * 1024)), 1, 0x400)
    x['ynr_hi_min_adj'] = clip(ci(f32(s['hi_min_adj'] * 64)), 0, 0x3f)
    x['ynr_high_thred_adj'] = clip(ci(f32(f32(s['high_thred_adj'] * fS) * 64)), 0, 0x7ff)
    x['ynr_high_retain_weight'] = clip(128 - ci(f32(s['high_weight'] * 128)), 0, 0x80)
    x['ynr_hi_edge_thed'] = clip(ci(s['hi_edge_thed']), 0, 0xff)
    w2 = ci(f32(f32(s['base_filter_weight3'] * 64) / 2) + 0.5)
    w1 = ci(f32(f32(s['base_filter_weight2'] * 64) / 2) + 0.5)
    w0 = 64 - w1 * 2 - w2 * 2
    x['ynr_base_filter_weight'] = [clip(w0, 0, 0x40), clip(w1, 0, 0x1f), clip(w2, 0, 0xf)]
    x['ynr_frame_full_size'] = 0
    x['ynr_lbf_weight_thres'] = clip(ci(f32(s['low_lbf_weight_thresh'] * 1023)), 0, 0x3ff)
    for n, key in ((1, 'low_filt1_strength'), (2, 'low_filt2_strength')):
        sg = s[key]
        c1 = expf(f32(fdiv(-1.0, f32(f32(2 * sg) * sg))))
        c0 = f32(c1 * c1)
        csum = f32(f32(1 + f32(4 * c1)) + f32(4 * c0))
        a0 = ci(f32(f32(fdiv(c0, csum)) * 256) + 0.5)
        a1 = ci(f32(f32(fdiv(c1, csum)) * 256) + 0.5)
        a2 = 256 - a0 * 4 - a1 * 4
        x['ynr_low_gauss%d_coeff' % n] = [clip(a0, 0, 0x3f), clip(a1, 0, 0x3f), clip(a2, 0, 0x100)]
    x['ynr_direction_weight'] = [clip(ci(f32(v * 16)), 0, 0x10) for v in s['high_direction_weight']]
    lpx, ls, hs = [], [], []
    for i in range(17):
        lpx.append(clip(s['lumaPoint'][i], 0, 0x400))
        ls.append(clip(ci(f32(f32(s['sigma'][i] * s['lci']) * 8)), 0, 0xfff))
        hs.append(clip(ci(f32(f32(s['sigma'][i] * s['hci']) * 8)), 0, 0xfff))

    def curve(sg, pts, rat):
        out = []
        for i in range(17):
            px = lpx[i]
            j = 0
            while j < 6 and not (px <= pts[j]):
                j += 1
            if j <= 0:
                rate = rat[0]
            elif j >= 6:
                rate = rat[5]
            else:
                rate = f32(fdiv(f32(float(px) - pts[j - 1]), f32(pts[j] - pts[j - 1])))
                rate = f32(rat[j - 1] + f32(rate * f32(rat[j] - rat[j - 1])))
            out.append(clip(ci(f32(rate * sg[i])), 0, 0xfff))
        return out
    x['ynr_luma_points_x'] = lpx
    x['ynr_lsgm_y'] = curve(ls, s['lo_lumaPoint'], s['lo_ratio'])
    x['ynr_hsgm_y'] = curve(hs, s['hi_lumaPoint'], s['hi_ratio'])
    x['ynr_rnr_strength'] = [clip(ci(f32(v * 16)), 0, 0xff) for v in s['rnr_strength']]
    return x

# ---------------------------------------------------------------------------
# CNR v2
# ---------------------------------------------------------------------------


def cnr_init(db, snr):
    tidx = setting_idx(db['TuningPara']['Setting'], snr)
    tun = db['TuningPara']['Setting'][tidx]['Tuning_ISO']
    p = {'enable': int(db['TuningPara']['enable']), 'iso': [0.0] * MAX_ISO,
         'rows': [dict() for _ in range(MAX_ISO)],
         'kernel_5x5': [f32(v) for v in db['TuningPara']['Kernel_Coeff']['kernel_5x5']]}
    FL = ['global_gain', 'global_gain_alpha', 'local_gain_scale', 'color_sat_adj',
          'color_sat_adj_alpha', 'hf_spikes_reducion_strength', 'hf_denoise_strength',
          'hf_color_sat', 'hf_denoise_alpha', 'thumb_spikes_reducion_strength',
          'thumb_denoise_strength', 'thumb_color_sat', 'lf_denoise_strength',
          'lf_color_sat', 'lf_denoise_alpha']
    for i, t in enumerate(tun[:MAX_ISO]):
        r = p['rows'][i]
        p['iso'][i] = f32(t['iso'])
        r['hf_bypass'] = ci(f32(t['hf_bypass']))
        r['lf_bypass'] = ci(f32(t['lf_bypass']))
        for k in FL:
            r[k] = f32(t[k])
        r['gain_adj_strength_ratio'] = [ci(f32(v)) for v in t['gain_adj_strength_ratio']]
        r['hf_bf_wgt_clip'] = int(t['hf_bf_wgt_clip'])
    return p


def interp_cnr_v2(lo, hi, vlo, vhi, iso):
    if iso <= lo:
        return vlo
    if iso >= hi:
        return vhi
    return f32(f32(f32(float(iso - lo) / float(hi - lo)) * f32(vhi - vlo)) + vlo)


def cnr_select(p, iso):
    piso, R, N = p['iso'], p['rows'], MAX_ISO
    gl = gh = il = ih = idx = 0
    for i in range(N - 1):             # no break: the last matching interval wins
        if iso >= piso[i] and iso <= piso[i + 1]:
            gl, gh, il, ih = ci(piso[i]), ci(piso[i + 1]), i, i + 1
            idx = il if (iso - piso[i]) < (piso[i + 1] - iso) else ih
    if iso < piso[0]:
        gl, gh, il, ih, idx = ci(piso[0]), ci(piso[1]), 0, 1, 0
    if iso > piso[N - 1]:
        gl, gh, il, ih, idx = ci(piso[N - 2]), ci(piso[N - 1]), N - 2, N - 1, N - 1
    I = lambda k: interp_cnr_v2(gl, gh, R[il][k], R[ih][k], iso)
    s = {'enable': p['enable'], 'hf_bypass': R[idx]['hf_bypass'], 'lf_bypass': R[idx]['lf_bypass'],
         'hf_bf_wgt_clip': R[idx]['hf_bf_wgt_clip'], 'kernel_5x5': list(p['kernel_5x5'])}
    for k in ('global_gain', 'global_gain_alpha', 'local_gain_scale', 'color_sat_adj',
              'color_sat_adj_alpha', 'hf_spikes_reducion_strength', 'hf_denoise_strength',
              'hf_color_sat', 'hf_denoise_alpha', 'thumb_spikes_reducion_strength',
              'thumb_denoise_strength', 'thumb_color_sat', 'lf_denoise_strength',
              'lf_color_sat', 'lf_denoise_alpha'):
        s[k] = I(k)
    s['gain_adj_strength_ratio'] = [
        ci(interp_cnr_v2(gl, gh, float(R[il]['gain_adj_strength_ratio'][i]),
                         float(R[ih]['gain_adj_strength_ratio'][i]), iso)) for i in range(13)]
    return s


def cnr_fix(s, fS=1.0):
    fS = f32(fS)
    if fS <= 0:
        fS = f32(0.000001)
    log2e = ci(f32(f32(0.8493) * (1 << 14)))   # RK_CNR_V2_log2e 6 + SIGMA_FIX_BIT 8
    x = {}
    x['cnr_thumb_mix_cur_en'] = 0
    x['cnr_exgain_bypass'] = 0
    x['cnr_hq_bila_bypass'] = s['hf_bypass'] & 0xff
    x['cnr_lq_bila_bypass'] = s['lf_bypass'] & 0xff
    x['cnr_en_i'] = s['enable'] & 0xff
    x['cnr_global_gain'] = clip(ci(f32(s['global_gain'] * 16)), 0, 1023)
    x['cnr_global_gain_alpha'] = clip(ci(f32(s['global_gain_alpha'] * 8)), 0, 8)
    x['cnr_gain_iso'] = clip(ci(f32(s['local_gain_scale'] * 128)), 0, 128)
    x['cnr_gain_offset'] = clip(ci(f32(s['color_sat_adj_alpha'] * 16)), 0, 16)
    x['cnr_gain_1sigma'] = clip(ci(f32(s['color_sat_adj'] * 1)), 0, 255)
    x['cnr_gain_uvgain0'] = clip(ci(f32(f32(fdiv(s['hf_color_sat'], fS)) * 16)), 0, 127)
    x['cnr_gain_uvgain1'] = clip(ci(f32(f32(fdiv(s['lf_color_sat'], fS)) * 16)), 0, 127)
    x['cnr_lmed3_alpha'] = clip(ci(f32(s['thumb_spikes_reducion_strength'] * 16)), 0, 16)
    tds = ci(f32(fdiv(f32(fdiv(float(log2e), s['thumb_denoise_strength'])), fS)))
    tcs = ci(f32(f32(fdiv(s['thumb_color_sat'], fS)) * 16))
    tmpBit = 10 + 6 + 4 - 6
    sgmRatio = 1 << 4
    ky = (sgmRatio * (1 << 4)) >> 4
    kuv = (sgmRatio * tcs) >> 4
    ky = min(ky, (1 << 8) - 1)
    kuv = min(kuv, (1 << 8) - 1)
    x['cnr_lbf5_gain_y'] = clip((tds * ky + (1 << (tmpBit - 1))) >> tmpBit, 0, 15)
    x['cnr_lbf5_gain_c'] = clip((tds * kuv + (1 << (tmpBit - 1))) >> tmpBit, 0, 63)
    x['cnr_lbf5_weit_d'] = [clip(ci(f32(k * 128)), 0, 128) for k in s['kernel_5x5']]
    x['cnr_hmed3_alpha'] = clip(ci(f32(s['hf_spikes_reducion_strength'] * 16)), 0, 16)
    x['cnr_hbf5_sigma'] = clip(ci(f32(fdiv(f32(fdiv(float(log2e), s['hf_denoise_strength'])), fS))), 0, 8191)
    x['cnr_hbf5_min_wgt'] = clip(s['hf_bf_wgt_clip'], 0, 255)
    x['cnr_hbf5_weit_src'] = clip(ci(f32(f32(fdiv(s['hf_denoise_alpha'], fS)) * 128)), 0, 128)
    x['cnr_lbf3_sigma'] = clip(ci(f32(fdiv(f32(fdiv(float(log2e), s['lf_denoise_strength'])), fS))), 0, 8191)
    x['cnr_lbf5_weit_src'] = clip(ci(f32(f32(fdiv(s['lf_denoise_alpha'], fS)) * 128)), 0, 128)
    x['cnr_sigma_y'] = [clip(v, 0, 255) for v in s['gain_adj_strength_ratio']]
    return x

# ---------------------------------------------------------------------------
# SHARP v4
# ---------------------------------------------------------------------------


def sharp_init(db, snr):
    tidx = setting_idx(db['TuningPara']['Setting'], snr)
    tun = db['TuningPara']['Setting'][tidx]['Tuning_ISO']
    p = {'enable': int(db['TuningPara']['enable']),
         'kernel_sigma_enable': int(db['TuningPara']['kernel_sigma_enable']),
         'iso': [0] * MAX_ISO, 'rows': [dict() for _ in range(MAX_ISO)], 'luma_point': [0] * 8}
    for i, t in enumerate(tun[:MAX_ISO]):
        r = p['rows'][i]
        p['iso'][i] = ci(f32(t['iso']))
        lpar = t['luma_para']
        for j in range(8):
            p['luma_point'][j] = i16(ci(f32(lpar['luma_point'][j])))
        r['luma_sigma'] = [i16(ci(f32(v))) for v in lpar['luma_sigma']]
        r['hf_clip'] = [i16(ci(f32(v))) for v in lpar['hf_clip']]
        r['local_sharp_strength'] = [i16(ci(f32(v))) for v in lpar['local_sharp_strength']]
        for k in ('pbf_gain', 'pbf_add', 'pbf_ratio', 'gaus_ratio', 'sharp_ratio',
                  'bf_gain', 'bf_add', 'bf_ratio'):
            r[k] = f32(t[k])
        kp = t['kernel_para']
        r['prefilter_coeff'] = [f32(v) for v in kp['prefilter_coeff']]
        r['hfBilateralFilter_coeff'] = [f32(v) for v in kp['hfBilateralFilter_coeff']]
        # float GaussianFilter_coeff[6]; this IQ gives 3 values, the rest stay 0
        r['GaussianFilter_coeff'] = ([f32(v) for v in kp['GaussianFilter_coeff']] + [0.0] * 6)[:6]
        ks = t['kernel_sigma']
        for k in ('prefilter_sigma', 'hfBilateralFilter_sigma', 'GaussianFilter_sigma',
                  'GaussianFilter_radius'):
            r[k] = f32(ks[k])
    return p


def sharp_select(p, iso):
    piso, R, N = p['iso'], p['rows'], MAX_ISO
    ratio, gl, gh = 0.0, 0, 0
    for i in range(N - 1):
        if piso[i] <= iso <= piso[i + 1]:
            ratio = f32(float(iso - piso[i]) / float(piso[i + 1] - piso[i]))
            gl, gh = i, i + 1
            break
    if iso < piso[0]:
        gl, gh, ratio = 0, 1, 0.0
    if iso > piso[N - 1]:
        gl, gh, ratio = N - 2, N - 1, 1.0
    lo, hi = R[gl], R[gh]
    s = {'enable': p['enable'], 'kernel_sigma_enable': p['kernel_sigma_enable']}
    for k in ('pbf_gain', 'pbf_add', 'pbf_ratio', 'gaus_ratio', 'sharp_ratio', 'bf_gain',
              'bf_add', 'bf_ratio', 'prefilter_sigma', 'GaussianFilter_sigma',
              'hfBilateralFilter_sigma'):
        s[k] = lerpf(ratio, lo[k], hi[k])
    for k, n in (('prefilter_coeff', 3), ('GaussianFilter_coeff', 6), ('hfBilateralFilter_coeff', 3)):
        s[k] = [lerpf(ratio, lo[k][i], hi[k][i]) for i in range(n)]
    sh = lambda a, b: f32(f32(ratio * float(b - a)) + a)   # INTERP_V4 on shorts
    s['luma_point'] = list(p['luma_point'])
    s['luma_sigma'] = [i16(ci(sh(lo['luma_sigma'][i], hi['luma_sigma'][i]))) for i in range(8)]
    s['hf_clip'] = [i16(ROUND_F(sh(lo['hf_clip'][i], hi['hf_clip'][i]))) for i in range(8)]
    s['local_sharp_strength'] = [i16(ROUND_F(sh(lo['local_sharp_strength'][i],
                                                 hi['local_sharp_strength'][i]))) for i in range(8)]
    tmpf = lerpf(ratio, lo['GaussianFilter_radius'], hi['GaussianFilter_radius'])
    s['GaussianFilter_radius'] = 2 if tmpf > 1.5 else 1
    return s


def _gauss(sigma, dis, weights):
    e = 2.71828182845905
    c = []
    for d in dis:
        ex = fdiv(fdiv(-f32(d) / 2.0, sigma), sigma)       # double
        try:
            v = math.pow(e, ex)
        except OverflowError:
            v = math.inf
        c.append(f32(v))
    tot = c[0]
    for w, v in zip(weights[1:], c[1:]):
        tot = f32(tot + f32(w * v))
    return [f32(fdiv(v, tot)) for v in c]


def sharp_fix(s, fP=1.0):
    fP = f32(fP)
    if fP <= 0:
        fP = f32(0.000001)
    x = {'sharp_clk_dis': 0, 'sharp_exgain_bypass': 0, 'sharp_center_mode': 0, 'sharp_bypass': 0,
         'sharp_en': s['enable'] & 0xff}
    x['sharp_sharp_ratio'] = clip(ROUND_F(f32(f32(s['sharp_ratio'] * fP) * 4)), 0, 127)
    x['sharp_bf_ratio'] = clip(ROUND_F(f32(f32(fdiv(s['bf_ratio'], fP)) * 128)), 0, 128)
    x['sharp_gaus_ratio'] = clip(ROUND_F(f32(f32(fdiv(s['gaus_ratio'], fP)) * 128)), 0, 128)
    x['sharp_pbf_ratio'] = clip(ROUND_F(f32(f32(fdiv(s['pbf_ratio'], fP)) * 128)), 0, 128)
    lp = s['luma_point']
    x['sharp_luma_dx'] = [clip(ci(f32(fdiv(logf(float(lp[i + 1] - lp[i])), logf(2.0)))), 0, 15)
                          for i in range(7)]
    for pre, g, a in (('pbf', 'pbf_gain', 'pbf_add'), ('bf', 'bf_gain', 'bf_add')):
        den = [f32(f32(s['luma_sigma'][i] * s[g]) + s[a]) for i in range(8)]
        mn = 65536
        for d in den:
            cur = FLOOR(f32(fdiv(d, fP)))
            mn = min(mn, cur)
        b0 = i16(FLOOR(f32(fdiv(logf(float(mn)), logf(2.0)))))
        b2 = i16(9 + b0)
        x['sharp_%s_sigma_shift' % pre] = clip(b2 - 5, 0, 15)
        x['sharp_%s_sigma_inv' % pre] = [
            clip(i16(ROUND_F(f32(f32(f32(fdiv(1.0, d)) * fP) * float(1 << b2)))), 0, 1023)
            for d in den]
    x['sharp_ehf_th'] = [clip(ci(f32(float(v) * fP)), 0, 1023) for v in s['local_sharp_strength']]
    x['sharp_clip_hf'] = [clip(ci(f32(float(v) * fP)), 0, 1023) for v in s['hf_clip']]
    ks = s['kernel_sigma_enable']
    pc = _gauss(s['prefilter_sigma'], [0.0, 1.0, 2.0], [1, 4, 4]) if ks else s['prefilter_coeff']
    bc = _gauss(s['hfBilateralFilter_sigma'], [0.0, 1.0, 2.0], [1, 4, 4]) if ks else s['hfBilateralFilter_coeff']
    if ks:
        dis = [0.0, 1.0, 2.0, 4.0, 5.0, 8.0] if s['GaussianFilter_radius'] == 2 else \
              [0.0, 1.0, 2.0, 1000.0, 1000.0, 1000.0]
        gc = _gauss(s['GaussianFilter_sigma'], dis, [1, 4, 4, 4, 8, 4])
    else:
        gc = s['GaussianFilter_coeff']
    for name, c, w in (('pbf_coef', pc, [1, 4, 4]), ('bf_coef', bc, [1, 4, 4]),
                       ('gaus_coef', gc, [1, 4, 4, 4, 8, 4])):
        r = [clip(ROUND_F(f32(v * 128)), 0, 127) for v in c]
        off = 128 - sum(wi * ri for wi, ri in zip(w, r))
        r[0] = clip(r[0] + off, 0, 127)
        x['sharp_' + name] = r
    return x

# ---------------------------------------------------------------------------
# rkaiq fix struct -> rkisp2 uAPI fields
# ---------------------------------------------------------------------------

FRAME_SIZE = {'ynr': {'rnr_center_h', 'rnr_center_v', 'rnr_max_r', 'local_gainscale',
                      'frame_full_size'}, 'cnr': set(), 'sharp': set()}

# Interpolation class of each uAPI field ('lin' is the default).
INVERSE = {'ynr': {'low_bf_inv'}, 'cnr': {'hbf5_sigma', 'lbf3_sigma'},
           'sharp': {'pbf_sigma_inv', 'bf_sigma_inv'}}
DISCRETE = {
    'ynr': {'rnr_en', 'thumb_mix_cur_en', 'flt1x1_bypass_sel', 'sft5x5_bypass', 'flt1x1_bypass',
            'lgft3x3_bypass', 'lbft5x5_bypass', 'bft3x3_bypass', 'base_filter_weight',
            'low_gauss1_coeff0', 'low_gauss1_coeff1', 'low_gauss1_coeff2',
            'low_gauss2_coeff0', 'low_gauss2_coeff1', 'low_gauss2_coeff2'},
    'cnr': {'thumb_mix_cur_en', 'lq_bila_bypass', 'hq_bila_bypass', 'exgain_bypass',
            'lbf5_weit_d', 'hbf5_min_wgt'},
    'sharp': {'bypass', 'center_mode', 'exgain_bypass', 'luma_dx', 'bf_sigma_shift',
              'pbf_sigma_shift', 'pbf_coef', 'bf_coef', 'gaus_coef'},
}

# Register range per uAPI field = rkaiq's CLIP upper bound (used for the 2% rule).
RANGE = {
    'ynr': {'global_gain': 1023, 'localgain_adj_thresh': 0x3ff, 'localgain_adj': 0xff,
            'low_bf_inv': 0x3fff, 'low_thred_adj': 0x7ff, 'low_peak_supress': 0x80,
            'low_edge_adj_thresh': 0x3ff, 'low_dist_adj': 0x1ff, 'low_center_weight': 0x400,
            'high_thred_adj': 0x7ff, 'hi_min_adj': 0x3f, 'lbf_weight_thres': 0x3ff,
            'low_gauss1_coeff2': 0x100, 'low_gauss2_coeff2': 0x100, 'luma_points_x': 0x400,
            'lsgm_y': 0xfff, 'hsgm_y': 0xfff, 'rnr_en': 1, 'thumb_mix_cur_en': 1,
            'global_gain_alpha': 8, 'flt1x1_bypass_sel': 3, 'sft5x5_bypass': 1,
            'flt1x1_bypass': 1, 'lgft3x3_bypass': 1, 'lbft5x5_bypass': 1, 'bft3x3_bypass': 1,
            'low_bi_weight': 0x80, 'low_weight': 0x80, 'hi_edge_thed': 0xff,
            'high_retain_weight': 0x80, 'base_filter_weight': 0x40, 'low_gauss1_coeff0': 0x3f,
            'low_gauss1_coeff1': 0x3f, 'low_gauss2_coeff0': 0x3f, 'low_gauss2_coeff1': 0x3f,
            'direction_weight': 0x10, 'rnr_strength': 0xff},
    'cnr': {'global_gain': 1023, 'hbf5_sigma': 8191, 'lbf3_sigma': 8191, 'lbf5_weit_src': 128,
            'thumb_mix_cur_en': 1, 'lq_bila_bypass': 1, 'hq_bila_bypass': 1, 'exgain_bypass': 1,
            'global_gain_alpha': 8, 'gain_1sigma': 255, 'gain_offset': 16, 'gain_iso': 128,
            'gain_uvgain': 127, 'lmed3_alpha': 16, 'lbf5_gain_c': 63, 'lbf5_gain_y': 15,
            'lbf5_weit_d': 128, 'hmed3_alpha': 16, 'hbf5_weit_src': 128, 'hbf5_min_wgt': 255,
            'sigma_y': 255},
    'sharp': {'pbf_sigma_inv': 1023, 'bf_sigma_inv': 1023, 'ehf_th': 1023, 'clip_hf': 1023,
              'bypass': 1, 'center_mode': 1, 'exgain_bypass': 1, 'pbf_ratio': 128,
              'gaus_ratio': 128, 'bf_ratio': 128, 'sharp_ratio': 127, 'luma_dx': 15,
              'bf_sigma_shift': 15, 'pbf_sigma_shift': 15, 'pbf_coef': 127, 'bf_coef': 127,
              'gaus_coef': 127},
}

STRUCTS = {'ynr': 'rkisp2_params_ynr', 'cnr': 'rkisp2_params_cnr', 'sharp': 'rkisp2_params_sharp'}
ALGO = {'ynr': 'LumaNoiseReduction', 'cnr': 'ChromaNoiseReduction', 'sharp': 'Sharpen'}
BLOCK = {'ynr': 'YNR (22)', 'cnr': 'CNR (23)', 'sharp': 'SHARP (24)'}
IQKEY = {'ynr': 'ynr_v3', 'cnr': 'cnr_v2', 'sharp': 'sharp_v4'}


def parse_uapi(path):
    """Field list [(name, count or None)] of the three structs, from rkisp2-config.h."""
    txt = open(path).read()
    defs = dict(re.findall(r'^#define\s+(\w+)\s+(\d+)\s*$', txt, re.M))
    out = {}
    for mod, sname in STRUCTS.items():
        m = re.search(r'struct %s \{(.*?)\} __attribute__' % sname, txt, re.S)
        if not m:
            sys.exit('uapi: struct %s not found in %s' % (sname, path))
        fields = []
        for ctype, name, cnt in re.findall(r'^\s*(__u8|__u16|__u32)\s+(\w+)(?:\[(\w+)\])?;', m.group(1), re.M):
            if name == 'reserved':
                continue
            n = None if not cnt else int(defs.get(cnt, cnt))
            fields.append((name, n, ctype))
        out[mod] = fields
    return out


def ku_value(mod, name, fx):
    if mod == 'ynr':
        m = re.match(r'low_gauss([12])_coeff([012])$', name)
        if m:
            return fx['ynr_low_gauss%s_coeff' % m.group(1)][int(m.group(2))]
        alias = {'rnr_center_h': 'ynr_rnr_center_coorh', 'rnr_center_v': 'ynr_rnr_center_coorv'}
        return fx[alias.get(name, 'ynr_' + name)]
    if mod == 'cnr':
        if name == 'gain_uvgain':
            return [fx['cnr_gain_uvgain0'], fx['cnr_gain_uvgain1']]
        return fx['cnr_' + name]
    return fx['sharp_' + name]


def camel(name):
    head, *rest = name.split('_')
    return head + ''.join(w[:1].upper() + w[1:] for w in rest)


def kind(mod, name):
    if name in INVERSE[mod]:
        return 'inv'
    if name in DISCRETE[mod]:
        return 'disc'
    return 'lin'


class Model:
    def __init__(self, iq, snr, full_kernels=False):
        sc = scene(iq)
        self.p = {'ynr': ynr_init(sc['ynr_v3'], snr), 'cnr': cnr_init(sc['cnr_v2'], snr),
                  'sharp': sharp_init(sc['sharp_v4'], snr)}
        if full_kernels:
            # Not rkaiq-exact for this IQ: take rkaiq's kernel_sigma_enable 0
            # path, i.e. the static kernel_para coefficient arrays.
            self.p['sharp']['kernel_sigma_enable'] = 0

    def fix(self, mod, iso, width=0, height=0):
        p = self.p[mod]
        if mod == 'ynr':
            return ynr_fix(ynr_select(p, iso), 1.0, width, height)
        if mod == 'cnr':
            return cnr_fix(cnr_select(p, iso))
        return sharp_fix(sharp_select(p, iso))

    def row(self, mod, iso, fields):
        fx = self.fix(mod, iso)
        return {n: ku_value(mod, n, fx) for n, _, _ in fields if n not in FRAME_SIZE[mod]}

# ---------------------------------------------------------------------------
# IPA interpolation model and the midpoint check
# ---------------------------------------------------------------------------


def rnd(v):
    return int(math.floor(v + 0.5))


def sharp_sigma_renorm(a, b, t, inv, sh):
    """SHARP pbf/bf sigma_inv + sigma_shift between rows a and b, 0 < t < 1.

    The registers are inv[i] = round(2^(shift+5) / sigma[i]) with
    shift = floor(log2(floor(min sigma))) + 4 (sharp_fix_transfer_V4), so:
      sigma_a[i] = 2^(shift_a+5) / inv_a[i], same for b (as doubles)
      sigma[i]   = sigma_a[i] + t * (sigma_b[i] - sigma_a[i])
      b0         = floor(log2(max(1, floor(min_i sigma[i]))))
      shift      = clamp(b0 + 4, 0, 15)
      inv[i]     = clamp(floor(2^(b0+9) / sigma[i] + 0.5), 0, 1023)
    If any inv of either row is 0 it returns None (caller keeps the plain
    inverse lerp and the nearer row's shift)."""
    if min(a[inv]) <= 0 or min(b[inv]) <= 0:
        return None
    sig = [2.0 ** (a[sh] + 5) / x + t * (2.0 ** (b[sh] + 5) / y - 2.0 ** (a[sh] + 5) / x)
           for x, y in zip(a[inv], b[inv])]
    b0 = int(math.floor(math.log2(max(1, int(math.floor(min(sig)))))))
    return clip(b0 + 4, 0, 15), [clip(rnd(2.0 ** (b0 + 9) / v), 0, 1023) for v in sig]


def ipa_lerp(mod, a, b, ga, gb, g, renorm=True):
    """What the IPA computes between rows a (gain ga) and b (gain gb) at gain g.

    At (or outside) a row gain the row itself is used unchanged. In between:
    'lin' fields lerp, round half up, clamp; 'inv' fields 1/lerp(1/a,1/b);
    'disc' fields from the nearer row (a if t <= 0.5). For SHARP the
    pbf/bf sigma_inv and sigma_shift then use sharp_sigma_renorm()
    (renorm=False gives the plain plan-2.4 rule, for the report only).
    """
    t = (g - ga) / (gb - ga)
    if t <= 0:
        return dict(a)
    if t >= 1:
        return dict(b)
    near = a if t <= 0.5 else b
    out = {}
    for n in a:
        k = kind(mod, n)
        va, vb = a[n], b[n]
        scal = not isinstance(va, list)
        la, lb = ([va], [vb]) if scal else (va, vb)
        if k == 'disc':
            r = list(near[n]) if not scal else [near[n]]
        else:
            r = []
            for x, y in zip(la, lb):
                if k == 'inv' and x > 0 and y > 0:
                    v = 1.0 / ((1 - t) / x + t / y)
                else:
                    v = x + t * (y - x)
                r.append(clip(rnd(v), 0, RANGE[mod][n]))
        out[n] = r[0] if scal else r
    if renorm and mod == 'sharp':
        for pre in ('pbf', 'bf'):
            inv, sh = pre + '_sigma_inv', pre + '_sigma_shift'
            r = sharp_sigma_renorm(a, b, t, inv, sh)
            if r is not None:
                out[sh], out[inv] = r
    return out


def tol(mod, n):
    return max(2, 0.02 * RANGE[mod][n])


def compare(mod, ipa, rk):
    worst, fails = None, []
    for n in rk:
        xs = ipa[n] if isinstance(ipa[n], list) else [ipa[n]]
        ys = rk[n] if isinstance(rk[n], list) else [rk[n]]
        for i, (x, y) in enumerate(zip(xs, ys)):
            e = abs(x - y)
            lim = tol(mod, n)
            tag = n if len(ys) == 1 else '%s[%d]' % (n, i)
            if worst is None or e / lim > worst[1] / worst[2]:
                worst = (tag, e, lim, x, y)
            if e > lim:
                fails.append((tag, x, y, e, lim))
    return worst, fails


ISO_PER_GAIN = 50   # rkaiq: ISO = again x dgain x 50


def gain_mid_iso(ga, gb):
    return int(round(math.sqrt(ga * gb) * ISO_PER_GAIN))


def build_tables(model, fields, iq_isos, max_gain, report):
    tables = {}
    for mod in ('ynr', 'cnr', 'sharp'):
        isos = [i for i in iq_isos if i / ISO_PER_GAIN <= max_gain + 1e-9]
        rows = [(iso, model.row(mod, iso, fields[mod])) for iso in isos]
        report.append('')
        report.append('== %s (%s), %d IQ rows ISO %d..%d' % (ALGO[mod], IQKEY[mod], len(rows),
                                                            isos[0], isos[-1]))
        report.append('   tolerance per field: max(2 LSB, 2% of rkaiq CLIP range)')
        added = []
        final = []
        for (ia, a), (ib, b) in zip(rows, rows[1:]):
            final.append((ia, a))
            ga, gb = ia / ISO_PER_GAIN, ib / ISO_PER_GAIN
            im = gain_mid_iso(ga, gb)
            gm = im / ISO_PER_GAIN
            rk = model.row(mod, im, fields[mod])
            ipa = ipa_lerp(mod, a, b, ga, gb, gm)
            worst, fails = compare(mod, ipa, rk)
            line = '   gain %7.2f..%-7.2f mid %7.2f (ISO %5d): worst %-22s ipa %5d rk %5d err %4d tol %5.1f  %s' % (
                ga, gb, gm, im, worst[0], worst[3], worst[4], worst[1], worst[2],
                'FAIL -> add row' if fails else 'ok')
            report.append(line)
            for f in fails:
                report.append('        fail %-22s ipa %5d rk %5d err %4d tol %5.1f' % (f[0], f[1], f[2], f[3], f[4]))
            if mod == 'sharp':
                ipa2 = ipa_lerp(mod, a, b, ga, gb, gm, renorm=False)
                w2, f2 = compare(mod, ipa2, rk)
                report.append('        info: plain 1/lerp(1/a,1/b) on raw sigma_inv (not used): worst %s err %d tol %.1f, %d fails' % (
                    w2[0], w2[1], w2[2], len(f2)))
            if fails:
                added.append(im)
                final.append((im, rk))
                # one level only: re-check both halves, report, do not insert again
                for (ja, ra), (jb, rb) in (((ia, a), (im, rk)), ((im, rk), (ib, b))):
                    G = float(ISO_PER_GAIN)
                    h = gain_mid_iso(ja / G, jb / G)
                    rh = model.row(mod, h, fields[mod])
                    ih = ipa_lerp(mod, ra, rb, ja / G, jb / G, h / G)
                    w, ff = compare(mod, ih, rh)
                    report.append('        recheck %7.2f..%-7.2f mid %7.2f (ISO %5d): worst %-22s ipa %5d rk %5d err %4d tol %5.1f  %s' % (
                        ja / G, jb / G, h / G, h, w[0], w[3], w[4], w[1], w[2],
                        ('RESIDUAL %d fails' % len(ff)) if ff else 'ok'))
        final.append(rows[-1])
        report.append('   rows added: %s' % (', '.join('gain %s (ISO %d)' % (gfmt(i / ISO_PER_GAIN), i) for i in added) or 'none'))
        tables[mod] = final
    return tables

# ---------------------------------------------------------------------------
# YAML emission
# ---------------------------------------------------------------------------


def gfmt(g):
    t = '%g' % g
    return t if ('.' in t or 'e' in t) else t + '.0'


def yfmt(v):
    if isinstance(v, list):
        return '[ ' + ', '.join(str(x) for x in v) + ' ]'
    return str(v)


def emit_yaml(mod, rows, fields, meta):
    names = [(n, c) for n, c, _ in fields[mod] if n not in FRAME_SIZE[mod]]
    inv = [camel(n) for n, _ in names if kind(mod, n) == 'inv']
    disc = [camel(n) for n, _ in names if kind(mod, n) == 'disc']
    L = []
    L.append('# Generated by tools/rkaiq-iq-to-yaml.py (rk3588-cameras). Do not edit by hand.')
    L.append('# Source IQ: %s' % meta['iq_name'])
    L.append('#   sha256 %s' % meta['sha256'])
    L.append('# rkaiq module: %s, %s' % (IQKEY[mod], meta['funcs'][mod]))
    L.append('# rkaiq Setting: ' + SETTING_NOTE.replace('\n', '\n#   '))
    L.append('# Rows are register values (rkisp2-config.h struct %s, camelCase),' % STRUCTS[mod])
    L.append('#   keyed by sensor gain (again x dgain) with rkaiq\'s own mapping ISO = gain x 50,')
    L.append('#   so gain = ISO / 50. The IPA uses the measured sensor gain as is.')
    L.append('#   Rows cover gain %s..%s; the IPA holds the first/last row outside.' % (meta['gmin'], meta['gmax']))
    L.append('# Interpolation (IPA): at a row gain the row is used unchanged. Between rows a, b')
    L.append('#   with t = (g - ga) / (gb - ga): linear fields round(a + t (b - a)) (half up),')
    L.append('#   clamped to the field range.')
    if mod == 'sharp':
        L.append('#   pbfSigmaInv/pbfSigmaShift and bfSigmaInv/bfSigmaShift (renormalised sigma rule,')
        L.append('#   as sharp_fix_transfer_V4; doubles): sigma_a[i] = 2^(shift_a + 5) / inv_a[i],')
        L.append('#     same for b; sigma[i] = sigma_a[i] + t (sigma_b[i] - sigma_a[i]);')
        L.append('#     b0 = floor(log2(max(1, floor(min_i sigma[i])))); shift = clamp(b0 + 4, 0, 15);')
        L.append('#     inv[i] = clamp(floor(2^(b0 + 9) / sigma[i] + 0.5), 0, 1023).')
        L.append('#     If an inv of either row is 0: 1/lerp(1/a, 1/b) and the nearer row\'s shift.')
    elif inv:
        L.append('#   Inverse fields, stored in register units, interpolated as 1/lerp(1/a, 1/b):')
        L.append('#     ' + ', '.join(inv))
    if disc:
        L.append('#   Discrete fields, taken from the nearer row (not interpolated):')
        L.append('#     ' + ', '.join(disc))
    added = [i for i, _ in rows if i not in meta['iq_isos']]
    if added:
        L.append('# Midpoint rows added by the converter check: %s.' % ', '.join(
            'gain %s' % gfmt(i / ISO_PER_GAIN) for i in added))
    if mod == 'ynr':
        L.append('# Not stored, computed in configure() from the sensor size: rnrCenterH/V = w/2, h/2,')
        L.append('#   rnrMaxR (float-exponent of 16/(w^2+h^2)), localGainscale = 0x80, frameFullSize = 0.')
    if mod == 'sharp':
        L.append('# controls::Sharpness scales sharpRatio and clipHf.')
        if meta['full_kernels']:
            L.append('# KERNELS: --full-kernels. pbfCoef/bfCoef/gausCoef come from the IQ\'s static')
            L.append('#   kernel_para coefficient arrays (rkaiq\'s kernel_sigma_enable 0 path). This is')
            L.append('#   NOT what rkaiq programs for this IQ (see below); not rkaiq-exact.')
        L.append('# Note: the IQ sets kernel_sigma_enable 1 with every *_sigma 0, so rkaiq\'s')
        L.append('#   kernel math is 0/0 = NaN and the coefficients come out as pbfCoef/bfCoef')
        L.append('#   [127,0,0], gausCoef [127,0,0,0,0,0] (centre tap only). The default output')
        L.append('#   reproduces that as is; --full-kernels is an opt-in, non-rkaiq alternative.')
    L.append('  - %s:%s# %s' % (ALGO[mod], ' ' * max(1, 30 - len(ALGO[mod])), BLOCK[mod]))
    if mod in ('ynr', 'cnr'):
        L.append('      hqStrength: 1.0')
    L.append('      rows:')
    for iso, r in rows:
        gs = gfmt(iso / ISO_PER_GAIN)
        L.append('        - gain: %s%s# ISO %d%s' % (gs, ' ' * max(1, 18 - len(gs)), iso,
                                                  ' (midpoint row)' if iso not in meta['iq_isos'] else ''))
        for n, _ in names:
            L.append('          %s: %s' % (camel(n), yfmt(r[n])))
    return '\n'.join(L) + '\n'

# ---------------------------------------------------------------------------


# ---------------------------------------------------------------------------
# AE (stage 6): ae_calib -> Agc AeMeteringMode grids
# ---------------------------------------------------------------------------

AE_N = 15           # RAWAE / HIST_BIG grid
AE_LITE_N = 5       # AE lite grid

AE_IGNORED = ('CommCtrl.AecSpeed (libipa filter speed is fixed)',
              'CommCtrl.AecDelayFrmNum (DelayedControls)',
              'CommCtrl.AecAntiFlicker (no flicker control in rkisp2)',
              'CommCtrl.AecRunInterval, AecOpType, AecManualCtrl, AecFrameRateMode, AecEnvLvCalib',
              'LinearAeCtrl.ToleranceIn/Out, Evbias, StrategyMode, InitExp',
              'LinearAeCtrl.BackLightCtrl, OverExpCtrl (both Enable 0 in the imx708 IQ)',
              'HdrAeCtrl, IrisCtrl, SyncTest (rkaiq-only)')


def ae_calib(iq):
    try:
        sc = scene(iq)
    except (KeyError, IndexError, TypeError):
        sys.exit('--ae: IQ has no main_scene[0].sub_scene[0].scene_isp30')
    if 'ae_calib' not in sc:
        sys.exit('--ae: scene_isp30 has no ae_calib')
    return sc['ae_calib']


def ae_upsample(w25):
    """5x5 -> 15x15, each 5x5 cell becomes its 3x3 block (as the IPA does)."""
    assert len(w25) == AE_LITE_N * AE_LITE_N
    return [w25[(r // 3) * AE_LITE_N + c // 3] for r in range(AE_N) for c in range(AE_N)]


def ae_block_sums(w225):
    """15x15 -> 5x5 3x3 block sums (the IPA's AE lite weights)."""
    assert len(w225) == AE_N * AE_N
    out = [0] * (AE_LITE_N * AE_LITE_N)
    for r in range(AE_N):
        for c in range(AE_N):
            out[(r // 3) * AE_LITE_N + c // 3] += w225[r * AE_N + c]
    return out


def ae_grids(ae):
    cw = ae['CommCtrl'].get('AecGridWeight')
    if not isinstance(cw, list) or len(cw) != AE_N * AE_N:
        sys.exit('--ae: AecGridWeight must have %d entries' % (AE_N * AE_N))
    cw = [int(v) for v in cw]
    if any(v < 0 or v > 255 for v in cw) or sum(cw) == 0:
        sys.exit('--ae: AecGridWeight values must be 0..255 and not all 0')
    spot25 = [0] * 25
    spot25[12] = 1
    return [('Matrix', [1] * (AE_N * AE_N)),
            ('CentreWeighted', cw),
            ('Spot', ae_upsample(spot25))]


def ae_route(ae, max_again):
    """Route -> AeExposureMode arrays (us, total gain capped), time-0 point dropped."""
    r = ae['LinearAeCtrl']['Route']
    t = [ci(round(v * 1e6)) for v in r['TimeDot']]
    g = [min(f32(a) * f32(d), max_again) for a, d in zip(r['GainDot'], r['IspDGainDot'])]
    pts = [(ti, gi) for ti, gi in zip(t, g) if ti > 0]
    return [p[0] for p in pts], [round(p[1], 4) for p in pts]


def ae_setpoint(ae):
    d = ae['LinearAeCtrl']['DySetpoint']
    return list(d['ExpLevel']), [round(v / 255.0, 4) for v in d['DySetpoint']]


def ae_emit_yaml(grids, meta):
    L = ['# Generated by tools/rkaiq-iq-to-yaml.py --ae (rk3588-cameras). Do not edit by hand.',
         '# Source IQ: %s' % meta['iq_name'],
         '#   sha256 %s' % meta['sha256'],
         '# rkaiq: scene_isp30.ae_calib.CommCtrl.AecGridWeight (15x15, row-major).',
         '# Matrix is first, so it is the default mode. Spot is the 5x5',
         '#   centre cell upsampled (centre 3x3 cells). The Agc weights RAWAE3 cells with',
         '#   these, AE lite cells with their 3x3 block sums, and HIST_BIG0 with them',
         '#   normalised to a maximum of 0x20.',
         '      AeMeteringMode:']
    for name, w in grids:
        L.append('        %s: [' % name)
        for r in range(AE_N):
            row = ', '.join('%d' % v for v in w[r * AE_N:(r + 1) * AE_N])
            L.append('          %s%s' % (row, ',' if r < AE_N - 1 else ''))
        L.append('        ]')
    return '\n'.join(L) + '\n'


def ae_info(ae, max_again):
    lv, sp = ae_setpoint(ae)
    t, g = ae_route(ae, max_again)
    cw = ae['CommCtrl']['AecGridWeight']
    L = ['rkaiq-iq-to-yaml --ae reference (not put in any yaml)',
         'AecGridWeight: 15x15, sum %d, max %d at cell %d' % (sum(cw), max(cw), cw.index(max(cw))),
         'DySetpoint (LinearAeCtrl), target = setpoint / 255 (8-bit raw Y):',
         '  ExpLevel (time s x gain): %s' % lv,
         '  target:                   %s' % sp,
         '  (rkisp2 imx708.yaml relativeLuminanceTarget is 0.1; libcamera keys it by lux)',
         'Route (LinearAeCtrl) as an AeExposureMode, time-0 point dropped, gain = GainDot x',
         '  IspDGainDot capped at --max-again %g:' % max_again,
         '  exposureTime: [ %s ]' % ', '.join(str(v) for v in t),
         '  gain: [ %s ]' % ', '.join(gfmt(v) for v in g),
         'Ignored:']
    L += ['  ' + k for k in AE_IGNORED]
    return '\n'.join(L) + '\n'


# ---------------------------------------------------------------------------
# Tone (stage 7): adrc_calib_V2 (DRC v11), adehaze_calib_v30 (dehaze
# v11_duo), lut3d_calib (3DLUT v1) -> Drc, Dehaze and Lut3d snippets
# ---------------------------------------------------------------------------

TONE_SECTIONS = ('adrc_calib_V2', 'adehaze_calib_v30', 'lut3d_calib')
TONE_ALGO = {'drc': 'Drc', 'dehaze': 'Dehaze', 'lut3d': 'Lut3d'}
TONE_BLOCK = {'drc': 'DRC (25)', 'dehaze': 'DHAZ (26)', 'lut3d': '3DLUT (27)'}

# DRC v11 constants (algos/adrc/rk_aiq_types_adrc_algo_prvt.h)
DRC_Y_NUM = 17
DRC_GAIN_MIN, DRC_GAIN_MAX = 1.0, 8.0        # GAINMIN, DRCGAINMAX
DRC_OFFSET_POW2 = 8                          # SW_DRC_OFFSET_POW2_FIX
DRC_MOTION_SCL = 0                           # SW_DRC_MOTION_SCL_FIX
DRC_BILAT_WT_OFF = 255                       # SW_DRC_BILAT_WT_OFF_FIX
DRC_LOG_Q = 11                               # MFHDR_LOG_Q_BITS
DRC_RAW_BIT = 12                             # ISP_RAW_BIT
DRC_COMPRESS_Y_OFFSET = f32(0.0156)          # DRC_COMPRESS_Y_OFFSET
DRC_VALIDBITS = (DRC_RAW_BIT << DRC_LOG_Q) - (DRC_OFFSET_POW2 << DRC_LOG_Q)
DRC_DELTA_SCALEIN = (256 << DRC_LOG_Q) // DRC_VALIDBITS   # DELTA_SCALEIN_FIX = 64
# CalibrateDrcGainYV11: luma[i] = (1 - i/16)^2, as rkaiq's literal table
DRC_LUMA = [f32(v) for v in (1.0, 0.8789, 0.7656, 0.6602, 0.5625, 0.4727, 0.3906, 0.3164,
                             0.2500, 0.1914, 0.1406, 0.0977, 0.0625, 0.0352, 0.0156, 0.0039,
                             0.0)]
DRC_LUMA2 = [f32(v) for v in (0, 1024, 2048, 3072, 4096, 5120, 6144, 7168, 8192, 10240, 12288,
                              14336, 16384, 18432, 20480, 22528, 24576)]
# yaml key order = rkisp2_params_drc order; iir_weight is not stored (the IPA
# ramps it over iirFrames, as AdrcGetTuningProcResV11 does).
DRC_FIELDS = ('compres_scl', 'position', 'hpdetail_ratio', 'lpdetail_ratio', 'force_sgm_inv0',
              'space_sgm_inv0', 'space_sgm_inv1', 'range_sgm_inv0', 'range_sgm_inv1',
              'bilat_soft_thd', 'min_ogain', 'gain_y', 'compres_y', 'scale_y', 'offset_pow2',
              'delta_scalein', 'bilat_wt_off', 'weipre_frame', 'weicur_pix', 'motion_scl',
              'edge_scl', 'weig_bilat', 'weig_maxl', 'enable_soft_thd')

# Dehaze v11_duo (algos/adehaze/rk_aiq_types_adehaze_algo_prvt.h)
DHAZ_GAUS_H = [8, 4, 2]          # gaus_h0..2 = DEHAZE_GAUS_H4, _H1, _H0
DHAZ_SIGMA_LUT_FALLBACK = 0x200  # GetDehazeLocalGainSettingV11Duo, sigma sum 0
DHAZ_SIGMA_LUT_NUM = 17
# yaml key order = rkisp2_params_dhaz order. Not stored: yblk_th (the IPA
# computes it from yblkThRatio and the sink), sigma_idx ((i + 1) * 16),
# soft_wr_en and the adp_*_wr / hist_wr write-back fields (softWriteBack).
DHAZ_FIELDS = ('tmax_max', 'tmax_off', 'hist_min', 'hist_gratio', 'hist_scale', 'enhance_value',
               'enhance_chroma', 'iir_wt_sigma', 'iir_tmax_sigma', 'cfg_wt', 'cfg_gratio',
               'cfg_tmax', 'range_sima', 'dc_weitcur', 'bf_weight', 'enh_curve', 'sigma_lut',
               'round_en', 'enhance_en', 'air_lc_en', 'hpara_en', 'hist_en', 'dc_en',
               'yhist_th', 'dc_max_th', 'dc_min_th', 'wt_max', 'bright_max', 'bright_min',
               'tmax_base', 'dark_th', 'air_max', 'air_min', 'hist_k', 'hist_th_off',
               'iir_sigma', 'stab_fnum', 'iir_air_sigma', 'iir_pre_wet', 'cfg_air', 'cfg_alpha',
               'space_sigma_pre', 'space_sigma_cur', 'gaus_h')

LUT3D_GRID = 9
LUT3D_N = LUT3D_GRID ** 3        # 729, index b * 81 + g * 9 + r
LUT3D_MAX = (1023, 4095, 1023)   # r, g, b

TONE_IGNORED = (
    'adrc_calib_V2.DrcTuningPara.ByPassThr, Tolerance, damp (rkaiq recompute and damping;'
    ' the tables are fixed here)',
    'adrc_calib_V2.DrcTuningPara.OutPutLongFrame (0; HDR only)',
    'adrc_calib_V2.DrcTuningPara.CompressSetting.Manual_curve (Mode is COMPRESS_AUTO)',
    'adehaze_calib_v30.DehazeTuningPara.ByPassThr (rkaiq recompute threshold)',
    'MDehazeStrth / MEnhanceStrth / MEnhanceChromeStrth (rkaiq uapi level steps, default level)',
    'dehaze duo-ISP soft write-back (soft_wr_en, adp_*_wr, hist_wr): softWriteBack false',
    'dehaze sigma_lut from YNR v3 sigma (8 x sigma): fixed to rkaiq\'s 0x200 fallback',
    'lut3d_calib.MLut3D (all zeros, manual mode only; importing it gives a black frame)',
    'lut3d_calib.common.mode/gain_tolerance/wbgain_tolerance, ALut3D.damp_en (one profile)',
)


def tone_scene(iq):
    try:
        sc = scene(iq)
    except (KeyError, IndexError, TypeError):
        sys.exit('--tone: IQ has no main_scene[0].sub_scene[0].scene_isp30')
    for k in TONE_SECTIONS:
        if k not in sc:
            sys.exit('--tone: scene_isp30 has no %s' % k)
    return sc


def ClipValueV11Duo(posx, bit_int, bit_float):
    """rk_aiq_adehaze_algo_v11_duo.cpp ClipValueV11Duo: (int)(posx * 2^float),
    double multiply of a float, clamped to [0, 2^(int+float) - 1]."""
    hi = (1 << (bit_int + bit_float)) - 1
    return clip(ci(float(f32(posx)) * float(1 << bit_float)), 0, hi)


def interp_ratio(xs, c):
    """GetInterpRatioV11Duo / DrcGetInterpRatioV11 (float). Returns ratio, lo, hi."""
    n = len(xs)
    if c < xs[0]:
        return 0.0, 0, 0
    if c >= xs[n - 1]:
        return 0.0, n - 1, n - 1
    for i in range(n - 1):
        if xs[i] <= c < xs[i + 1]:
            return f32(fdiv(f32(c - xs[i]), f32(xs[i + 1] - xs[i]))), i, i + 1
    return 0.0, 0, 0


class EnvLv:
    """EnvLv-keyed IQ rows. A flat row gives its value; a non-flat one needs
    --envlv (rkaiq's interpolation at that point) and is refused otherwise."""

    def __init__(self, envlv):
        self.envlv = envlv
        self.notes = []
        self.nonflat = []

    def pick(self, name, data, key):
        xs = data.get('EnvLv', data.get('CtrlData'))
        ys = data.get(key)
        if not isinstance(xs, list) or not isinstance(ys, list) or not xs or len(xs) != len(ys):
            sys.exit('--tone: %s.%s: missing or length differs from EnvLv' % (name, key))
        xs = [f32(v) for v in xs]
        ys = [f32(v) for v in ys]
        if all(v == ys[0] for v in ys):
            n = '%s.%s: flat over %d EnvLv points = %s' % (name, key, len(xs), gfmt(ys[0]))
            if n not in self.notes:
                self.notes.append(n)
            return ys[0]
        if self.envlv is None:
            sys.exit('--tone: %s.%s is not flat over EnvLv (%s); give --envlv X'
                     % (name, key, ', '.join(gfmt(v) for v in ys)))
        r, lo, hi = interp_ratio(xs, f32(self.envlv))
        v = f32(f32(r * f32(ys[hi] - ys[lo])) + ys[lo])
        n = '%s.%s: not flat, at EnvLv %g = %s' % (name, key, self.envlv, gfmt(v))
        if n not in self.nonflat:
            self.nonflat.append(n)
        return v


def drc_dyn(db, env):
    t = db['DrcTuningPara']
    loc = t['LocalSetting']['LocalData']
    d = {'Enable': int(t['Enable']),
         'DrcGain': env.pick('DrcGain', t['DrcGain'], 'DrcGain'),
         'Alpha': env.pick('DrcGain', t['DrcGain'], 'Alpha'),
         'Clip': env.pick('DrcGain', t['DrcGain'], 'Clip'),
         'Strength': env.pick('HiLight', t['HiLight'], 'Strength'),
         'LocalWeit': env.pick('LocalData', loc, 'LocalWeit'),
         'LocalAutoEnable': ci(env.pick('LocalData', loc, 'LocalAutoEnable')),
         'LocalAutoWeit': env.pick('LocalData', loc, 'LocalAutoWeit'),
         'GlobalContrast': env.pick('LocalData', loc, 'GlobalContrast'),
         'LoLitContrast': env.pick('LocalData', loc, 'LoLitContrast')}
    ls = t['LocalSetting']
    for k in ('curPixWeit', 'preFrameWeit', 'Range_force_sgm', 'Range_sgm_cur', 'Range_sgm_pre'):
        d[k] = f32(ls[k])
    d['Space_sgm_cur'] = int(ls['Space_sgm_cur'])
    d['Space_sgm_pre'] = int(ls['Space_sgm_pre'])
    d['Scale_y'] = [int(v) for v in t['Scale_y']]
    d['Edge_Weit'] = f32(t['Edge_Weit'])
    d['IIR_frame'] = int(t['IIR_frame'])
    d['CompressMode'] = t['CompressSetting']['Mode']
    d['OutPutLongFrame'] = int(t.get('OutPutLongFrame', 0))
    if len(d['Scale_y']) != DRC_Y_NUM:
        sys.exit('--tone: Scale_y must have %d entries' % DRC_Y_NUM)
    if d['CompressMode'] != 'COMPRESS_AUTO':
        sys.exit('--tone: CompressSetting.Mode %s is not supported (COMPRESS_AUTO only)'
                 % d['CompressMode'])
    return d


def drc_gain_y(gain, alpha):
    # CalibrateDrcGainYV11: (unsigned short)(1024.0f * pow(DrcGain, 1 - alpha * luma[i]))
    out = []
    for lv in DRC_LUMA:
        e = f32(1.0 - f32(alpha * lv))
        out.append(ci(f32(1024.0 * f32(math.pow(gain, e)))))
    return out


def drc_expo(gain, l2s=1.0):
    """AdrcExpoParaProcessing (v11), linear: compres_scl, min_ogain, compres_y."""
    lr2 = f32(f32(fdiv(logf(f32(l2s * gain)), logf(2.0))) + 12.0)
    offsetbits = f32(DRC_OFFSET_POW2 * (1 << DRC_LOG_Q))
    hdrbits = f32(lr2 * (1 << DRC_LOG_Q))
    hdrvalid = f32(hdrbits - offsetbits)
    scl = ci(f32(fdiv(f32(12.0 * (1 << (DRC_LOG_Q * 2))), hdrvalid)))
    ogain = ci(f32(f32(f32(fdiv(1.0, f32(l2s * gain))) * (1 << 15)) + 0.5))
    validbits = f32(f32(DRC_RAW_BIT * (1 << DRC_LOG_Q)) - offsetbits)
    cy = []
    for l2 in DRC_LUMA2:
        cp = f32(fdiv(f32(validbits - 0.0), f32(f32(hdrvalid - validbits) + DRC_COMPRESS_Y_OFFSET)))
        cp2 = f32(validbits * f32(1.0 + cp))
        cp3 = f32(hdrvalid * cp)
        tmp = f32(fdiv(f32(l2 * hdrvalid), 24576.0))
        cy.append(ci(f32(fdiv(f32(tmp * cp2), f32(tmp + cp3)))))
    return scl, ogain, cy


def drc_regs(d, gain=None):
    """AdrcGetTuningProcResV11 + AdrcExpoParaProcessing, linear (L2S ratio 1).
    gain overrides DrcGain (the drc-on variant). Returns (regs, notes)."""
    g = d['DrcGain'] if gain is None else f32(gain)
    g = clip(g, DRC_GAIN_MIN, DRC_GAIN_MAX)
    notes = []
    r = {}
    S = lambda v, k: f32(v * k)
    r['position'] = ci(f32(S(d['Clip'], 256.0) + 0.5))
    r['hpdetail_ratio'] = ci(f32(S(d['LoLitContrast'], 4096.0) + 0.5))
    r['lpdetail_ratio'] = ci(f32(S(d['GlobalContrast'], 4096.0) + 0.5))
    r['weig_maxl'] = ci(f32(S(d['Strength'], 16.0) + 0.5))
    r['weig_bilat'] = ci(f32(S(d['LocalWeit'], 16.0) + 0.5))
    r['enable_soft_thd'] = d['LocalAutoEnable']
    r['bilat_soft_thd'] = min(ci(f32(S(d['LocalAutoWeit'], 16383.0) + 0.5)), 16383)
    r['gain_y'] = drc_gain_y(g, d['Alpha'])
    r['bilat_wt_off'] = DRC_BILAT_WT_OFF
    r['weicur_pix'] = ci(f32(S(d['curPixWeit'], 256.0) + 0.5))
    wp = ci(f32(S(d['preFrameWeit'], 256.0) + 0.5))
    if wp > 255:
        notes.append('weipre_frame: rkaiq computes (unsigned char)(preFrameWeit %s x 256'
                     % gfmt(d['preFrameWeit']))
        notes.append('  + 0.5) = %d, which overflows u8 (undefined in C). Clamped to 255'
                     ' (plan R4).' % wp)
        wp = 255
    r['weipre_frame'] = wp
    r['force_sgm_inv0'] = ci(f32(S(d['Range_force_sgm'], 8191.0) + 0.5))
    r['edge_scl'] = ci(f32(S(d['Edge_Weit'], 256.0) + 0.5))
    r['space_sgm_inv1'] = d['Space_sgm_cur'] & 0xffff
    r['space_sgm_inv0'] = d['Space_sgm_pre'] & 0xffff
    r['range_sgm_inv1'] = ci(f32(S(d['Range_sgm_cur'], 8191.0) + 0.5))
    r['range_sgm_inv0'] = ci(f32(S(d['Range_sgm_pre'], 8191.0) + 0.5))
    r['scale_y'] = list(d['Scale_y'])
    r['offset_pow2'] = DRC_OFFSET_POW2
    r['delta_scalein'] = DRC_DELTA_SCALEIN
    r['motion_scl'] = DRC_MOTION_SCL
    scl, og, cy = drc_expo(g)
    r['compres_scl'] = scl
    r['min_ogain'] = (1 << 15) if d['OutPutLongFrame'] else og
    r['compres_y'] = cy
    return r, g, notes


def dehaze_regs(db, env, on=False):
    """DehazeEnableSetting + AdehazeProcess (v11_duo, auto, CtrlDataType EnvLv).
    on=True is the dehaze-on variant (dc_en 1, enhance_en 0, hist_en 0,
    cfg_alpha 0). The DehazeData/EnhanceData/HistData values are always
    converted, also where rkaiq skips them because the switch is off."""
    t = db['DehazeTuningPara']
    ds, es, hs = t['dehaze_setting'], t['enhance_setting'], t['hist_setting']
    en = int(t['Enable'])
    if on:
        en, dset, eset, hset = 1, 1, 0, 0
    else:
        dset, eset, hset = int(ds['en']), int(es['en']), int(hs['en'])
    r = {}
    # DehazeEnableSetting: enhance alone also turns dc on
    r['dc_en'] = 1 if (dset or eset) else 0
    r['enhance_en'] = 1 if eset else 0
    r['hist_en'] = 1 if hset else 0
    r['cfg_alpha'] = clip(ci(f32(f32(0.0 if on else t['cfg_alpha']) * 256.0)), 0, 255)
    D, E, H = ds['DehazeData'], es['EnhanceData'], hs['HistData']
    p = lambda data, k, nm: env.pick(nm, data, k)
    for k, bi, bf in (('dc_min_th', 8, 0), ('dc_max_th', 8, 0), ('yhist_th', 8, 0),
                      ('dark_th', 8, 0), ('bright_min', 8, 0), ('bright_max', 8, 0),
                      ('wt_max', 0, 8), ('air_min', 8, 0), ('air_max', 8, 0),
                      ('tmax_base', 8, 0), ('tmax_off', 0, 10), ('tmax_max', 0, 10),
                      ('cfg_wt', 0, 8), ('cfg_air', 8, 0), ('cfg_tmax', 0, 10),
                      ('range_sigma', 0, 8), ('space_sigma_cur', 0, 8),
                      ('space_sigma_pre', 0, 8), ('bf_weight', 0, 8), ('dc_weitcur', 0, 8)):
        r['range_sima' if k == 'range_sigma' else k] = ClipValueV11Duo(p(D, k, 'DehazeData'), bi, bf)
    yblk = p(D, 'yblk_th', 'DehazeData')
    r['air_lc_en'] = 1 if ds['air_lc_en'] else 0
    r['stab_fnum'] = ClipValueV11Duo(ds['stab_fnum'], 5, 0)
    sg, ws, asg, ts, pw = (f32(ds[k]) for k in ('sigma', 'wt_sigma', 'air_sigma', 'tmax_sigma',
                                                 'pre_wet'))
    r['iir_sigma'] = clip(ci(f32(fdiv(256.0, sg))), 0, 255) if sg else 0x1
    r['iir_wt_sigma'] = (clip(ci(f32(fdiv(1024.0, f32(f32(8.0 * ws) + 0.5)))), 0, 0x7ff)
                         if ws >= 0 else 0x7ff)
    r['iir_air_sigma'] = clip(ci(f32(fdiv(1024.0, asg))), 0, 255) if asg else 0x8
    r['iir_tmax_sigma'] = clip(ci(f32(fdiv(1.0, ts))), 0, 0x7ff) if ts else 0x5f
    r['iir_pre_wet'] = clip(ci(f32(pw - 1.0)), 0, 15)
    r['gaus_h'] = list(DHAZ_GAUS_H)
    r['enhance_value'] = ClipValueV11Duo(p(E, 'enhance_value', 'EnhanceData'), 4, 10)
    r['enhance_chroma'] = ClipValueV11Duo(p(E, 'enhance_chroma', 'EnhanceData'), 4, 10)
    ec = es['enhance_curve']
    if len(ec) != 17:
        sys.exit('--tone: enhance_curve must have 17 entries')
    r['enh_curve'] = [ci(f32(v)) & 0xffff for v in ec]
    r['hist_gratio'] = ClipValueV11Duo(p(H, 'hist_gratio', 'HistData'), 5, 3)
    r['hist_th_off'] = ClipValueV11Duo(p(H, 'hist_th_off', 'HistData'), 8, 0)
    r['hist_k'] = ClipValueV11Duo(p(H, 'hist_k', 'HistData'), 3, 2)
    r['hist_min'] = ClipValueV11Duo(p(H, 'hist_min', 'HistData'), 1, 8)
    r['cfg_gratio'] = ClipValueV11Duo(p(H, 'cfg_gratio', 'HistData'), 5, 8)
    r['hist_scale'] = ClipValueV11Duo(p(H, 'hist_scale', 'HistData'), 5, 8)
    hp = 1 if hs['hist_para_en'] else 0
    r['hpara_en'] = hp if r['dc_en'] else 1
    r['sigma_lut'] = [DHAZ_SIGMA_LUT_FALLBACK] * DHAZ_SIGMA_LUT_NUM
    r['round_en'] = 1
    return {'enable': en, 'regs': r, 'yblk_th_ratio': yblk}


def lut3d_identity():
    """KU rkisp2_params_3dlut: r = (ri << 7) - (ri >> 3), g = (gi << 9) - (gi >> 3),
    b = (bi << 7) - (bi >> 3) at index b * 81 + g * 9 + r."""
    out = []
    for b in range(LUT3D_GRID):
        for g in range(LUT3D_GRID):
            for r in range(LUT3D_GRID):
                out.append(((r << 7) - (r >> 3), (g << 9) - (g >> 3), (b << 7) - (b >> 3)))
    return out


def lut3d_check(tab, what):
    if len(tab) != LUT3D_N:
        sys.exit('--tone: %s has %d entries, not %d' % (what, len(tab), LUT3D_N))
    for i, e in enumerate(tab):
        if any(v < 0 or v > m for v, m in zip(e, LUT3D_MAX)):
            sys.exit('--tone: %s entry %d %s out of range (r, b <= 1023, g <= 4095)'
                     % (what, i, list(e)))
    return tab


def lut3d_iq_look(db):
    """ALut3D.lutAll[0] (the one profile), index for index (Isp20Params.cpp
    copies look_up_table_r/g/b straight through)."""
    a = db['ALut3D']['lutAll']
    if len(a) != 1:
        sys.exit('--tone: ALut3D has %d profiles; only one is supported' % len(a))
    ga = a[0]['gain_alpha']['alpha']
    if any(f32(v) != 1.0 for v in ga):
        sys.exit('--tone: ALut3D gain_alpha.alpha is not all 1 (gain-varying look unsupported)')
    T = a[0]['Table']
    tab = list(zip(*(T['look_up_table_' + c] for c in 'rgb')))
    tab = [tuple(int(v) for v in e) for e in tab]
    return lut3d_check(tab, 'ALut3D %s' % a[0]['name']), a[0]['name']


def lut3d_rbswap(ident):
    """Validation cube from the identity: output R takes the input's B and
    output B the input's R (the phase-3 swap test)."""
    return [(b, g, r) for (r, g, b) in ident]


def lut3d_orientation(tab):
    """IQ orientation check (plan 3.3): entries 720..728 are b = 8, g = 8,
    r = 0..8, so r must ramp while g and b sit at their maxima."""
    run = tab[720:729]
    return (all(e[1] == 4095 and e[2] == 1023 for e in run) and
            all(y[0] >= x[0] for x, y in zip(run, run[1:])) and run[-1][0] == 1023 and
            run[0][0] < run[-1][0])


def tone_header(meta, title, lines):
    L = ['# Generated by tools/rkaiq-iq-to-yaml.py --tone (rk3588-cameras). Do not edit by hand.',
         '# Source IQ: %s' % meta['iq_name'],
         '#   sha256 %s' % meta['sha256'],
         '# ' + title]
    L += ['#   ' + l for l in lines]
    return L


def drc_emit_yaml(regs, enable, gain, iir_frames, meta, notes):
    lines = ['rkaiq: scene_isp30.adrc_calib_V2.DrcTuningPara, AdrcGetTuningProcResV11 +',
             '  AdrcExpoParaProcessing (DRC v11), linear: L2S ratio 1, CompressSetting AUTO.',
             'Register values (rkisp2-config.h struct rkisp2_params_drc, camelCase). Every',
             '  IQ table is EnvLv-keyed and flat, so one fixed set (see tone-info.txt).',
             'DrcGain %s%s.' % (gfmt(gain), ' (--drc-gain, opt-in variant; not the IQ value)'
                                if enable else ' (the IQ value; unity gainY)'),
             'iirWeight is not stored: the IPA sends the block on frames 0..iirFrames-1 with',
             '  iir_weight = round(64 (n - 1) / n), n = min(frame + 1, iirFrames), then stops.']
    if enable:
        lines.append('enable: true. Opt-in only; the IQ has DrcTuningPara.Enable 0.')
    else:
        lines.append('enable: false: the IQ has DrcTuningPara.Enable 0, so rkaiq bypasses DRC in')
        lines.append('  linear mode. The IPA sends no DRC block. The values are kept for reference.')
    lines += notes
    L = tone_header(meta, 'Drc, %s' % TONE_BLOCK['drc'], lines)
    L.append('  - %s:%s# %s' % (TONE_ALGO['drc'], ' ' * max(1, 30 - len(TONE_ALGO['drc'])),
                                TONE_BLOCK['drc']))
    L.append('      enable: %s' % ('true' if enable else 'false'))
    L.append('      iirFrames: %d' % iir_frames)
    for n in DRC_FIELDS:
        L.append('      %s: %s' % (camel(n), yfmt(regs[n])))
    return '\n'.join(L) + '\n'


def dehaze_emit_yaml(dh, on, meta):
    r = dh['regs']
    lines = ['rkaiq: scene_isp30.adehaze_calib_v30.DehazeTuningPara, DehazeEnableSetting +',
             '  GetDehazeParamsV11duo/GetEnhanceParamsV11duo/GetHistParamsV11duo (v11_duo).',
             'Register values (rkisp2-config.h struct rkisp2_params_dhaz, camelCase).']
    if on:
        lines += ['dehaze-on (opt-in variant, not the IQ switches): dcEn 1, enhanceEn 0,',
                  '  histEn 0, cfgAlpha 0 (adaptive air light).',
                  'Not for unite (dual-core) sinks until soft write-back exists (plan R3, Q7).']
    else:
        lines += ['IQ switches: Enable 1, dehaze/enhance/hist_setting.en 0, so the module is on',
                  '  with dcEn = enhanceEn = histEn = 0: a pass-through that still gives DHAZ',
                  '  stats. rkaiq does not compute the remaining fields in this state; they',
                  '  are converted anyway and have no effect on the image.']
    lines += ['Not stored: yblk_th = yblkThRatio x ceil(w/16) x ceil(h/16) from the ISP sink',
              '  (clamped to 255), sigma_idx = (i + 1) x 16, and the soft write-back fields.',
              'sigmaLut: rkaiq\'s 0x200 fallback (its YNR-coupled curve is deferred).',
              'softWriteBack false: soft_wr_en stays 0.']
    L = tone_header(meta, 'Dehaze, %s' % TONE_BLOCK['dehaze'], lines)
    L.append('  - %s:%s# %s' % (TONE_ALGO['dehaze'], ' ' * max(1, 30 - len(TONE_ALGO['dehaze'])),
                                TONE_BLOCK['dehaze']))
    L.append('      enable: %s' % ('true' if dh['enable'] else 'false'))
    L.append('      softWriteBack: false')
    L.append('      yblkThRatio: %s' % gfmt(dh['yblk_th_ratio']))
    for n in DHAZ_FIELDS:
        L.append('      %s: %s' % (camel(n), yfmt(r[n])))
    return '\n'.join(L) + '\n'


def lut3d_emit_yaml(kind_, tab, meta, name=None):
    if kind_ == 'identity':
        lines = ['Identity cube (rkisp2-config.h struct rkisp2_params_3dlut formula). The IQ has',
                 '  lut3d_calib.common.enable 0, so rkaiq bypasses the 3DLUT; the identity is',
                 '  its image-neutral equivalent with the module on.']
    elif kind_ == 'iq-look':
        lines = ['IQ look (opt-in only): lut3d_calib.ALut3D.lutAll[0] "%s", index for index.' % name,
                 '  A strong look, not the IQ default (common.enable 0). gain_alpha all 1.']
    else:
        lines = ['VALIDATION ONLY: R/B swap cube built from the identity (output R = input B,',
                 '  output B = input R). Not a tuning.']
    if kind_ != 'identity':
        lines += ['table: 729 [r, g, b] entries, index b * 81 + g * 9 + r (red fastest);',
                  '  one line per (b, g) run of 9. r and b are 10 bit, g 12 bit.']
    L = tone_header(meta, 'Lut3d, %s' % TONE_BLOCK['lut3d'], lines)
    L.append('  - %s:%s# %s' % (TONE_ALGO['lut3d'], ' ' * max(1, 30 - len(TONE_ALGO['lut3d'])),
                                TONE_BLOCK['lut3d']))
    if kind_ == 'identity':
        L.append('      identity: true')
        return '\n'.join(L) + '\n'
    L.append('      table: [')
    for k in range(LUT3D_N // LUT3D_GRID):
        run = tab[k * LUT3D_GRID:(k + 1) * LUT3D_GRID]
        L.append('        %s%s' % (', '.join('[ %d, %d, %d ]' % e for e in run),
                                   ',' if k < LUT3D_N // LUT3D_GRID - 1 else ''))
    L.append('      ]')
    return '\n'.join(L) + '\n'


def lut3d_stats(tab, ident):
    d = [abs(a - b) for e, i in zip(tab, ident) for a, b in zip(e, i)]
    return sum(d) / float(len(d)), max(d)


def tone_build(iq, drc_gain, envlv):
    sc = tone_scene(iq)
    env = EnvLv(envlv)
    d = drc_dyn(sc['adrc_calib_V2'], env)
    out = {}
    off, g0, n_off = drc_regs(d)
    on, g1, n_on = drc_regs(d, drc_gain)
    out['drc'] = (off, g0, n_off, d)
    out['drc-on'] = (on, g1, n_on, d)
    dz = sc['adehaze_calib_v30']
    out['dehaze'] = dehaze_regs(dz, env)
    out['dehaze-on'] = dehaze_regs(dz, env, on=True)
    lc = sc['lut3d_calib']
    ident = lut3d_identity()
    look, look_name = lut3d_iq_look(lc)
    out['lut3d'] = {'identity': ident, 'look': look, 'look_name': look_name,
                    'rbswap': lut3d_check(lut3d_rbswap(ident), 'rbswap'),
                    'enable': int(lc['common']['enable']),
                    'mlut_zero': all(int(v) == 0 for c in 'rgb'
                                     for v in lc['MLut3D']['Table']['look_up_table_' + c])}
    out['env'] = env
    return out


def tone_info(t, drc_gain, envlv):
    off, g0, n_off, d = t['drc']
    on, g1, _, _ = t['drc-on']
    lu = t['lut3d']
    m, mx = lut3d_stats(lu['look'], lu['identity'])
    L = ['rkaiq-iq-to-yaml --tone reference (not put in any yaml)',
         'Modules: DRC v11 (adrc_calib_V2), dehaze v11_duo (adehaze_calib_v30), 3DLUT v1',
         '  (lut3d_calib); RK/cmake/BuildOptions.cmake for ISP30.',
         'CtrlDataType: absent from this IQ; rkaiq\'s default is CTRLDATATYPE_ENVLV, and the',
         '  IQ rows are keyed by EnvLv. No row is ISO-keyed, so the gain = ISO / 50 mapping',
         '  of the stage-5 rows is not involved.',
         'EnvLv: %s' % ('every row flat, so one value each (no --envlv needed)'
                        if not t['env'].nonflat else
                        '--envlv %g used for the non-flat rows below' % envlv)]
    L += ['  ' + n for n in t['env'].nonflat]
    L += ['  ' + n for n in t['env'].notes]
    L += ['DRC: IQ Enable %d -> drc.yaml enable: false. DrcGain %s: gainY %s.'
          % (d['Enable'], gfmt(g0), 'flat 1024 (unity)' if set(off['gain_y']) == {1024}
             else 'not unity'),
          '  compresScl %d, minOgain %d, position %d, deltaScalein %d.'
          % (off['compres_scl'], off['min_ogain'], off['position'], off['delta_scalein'])]
    L += ['  ' + n for n in n_off]
    L += ['drc-on: --drc-gain %s (clamped to [1, 8] as rkaiq): gainY %s,'
          % (gfmt(drc_gain), on['gain_y']),
          '  compresScl %d, minOgain %d, compresY %s.' % (on['compres_scl'], on['min_ogain'],
                                                           on['compres_y'])]
    dz = t['dehaze']['regs']
    L += ['Dehaze: IQ switches -> enable %d dcEn %d enhanceEn %d histEn %d hparaEn %d airLcEn %d'
          % (t['dehaze']['enable'], dz['dc_en'], dz['enhance_en'], dz['hist_en'], dz['hpara_en'],
             dz['air_lc_en']),
          '  (rkaiq pass-through; it sets hpara_en/air_lc_en only inside the gated',
          '  GetHistParams/GetDehazeParams, so its own register there may be 0; no image effect',
          '  with dc/enhance/hist off). yblkThRatio %s: yblk_th 23 at 2304x1296, 93 at'
          % gfmt(t['dehaze']['yblk_th_ratio']),
          '  4608x2592 (the IPA computes it).',
          'dehaze-on: dcEn 1 enhanceEn 0 histEn 0 cfgAlpha 0.',
          '3DLUT: IQ common.enable %d (rkaiq bypass) -> lut3d-identity.yaml (identity: true).'
          % lu['enable'],
          '  IQ look "%s": mean |delta| from identity %.0f codes, max %d; orientation check'
          % (lu['look_name'], m, mx),
          '  (entries 720..728: r ramps, g 4095, b 1023): %s.'
          % ('PASS' if lut3d_orientation(lu['look']) else 'FAIL'),
          '  MLut3D: %s; never imported.' % ('all zeros' if lu['mlut_zero'] else 'NOT all zeros'),
          'Setting/SNR: none of the three modules has a Setting/SNR_Mode split; --snr unused.',
          'Ignored:']
    L += ['  ' + k for k in TONE_IGNORED]
    return '\n'.join(L) + '\n'


TONE_FILES = ('drc.yaml', 'drc-on.yaml', 'dehaze.yaml', 'dehaze-on.yaml', 'lut3d-identity.yaml',
              'lut3d-iq-look.yaml', 'lut3d-rbswap.yaml', 'tone-info.txt')


def tone_write(iq, raw, iq_path, out_dir, drc_gain, envlv):
    meta = {'iq_name': os.path.basename(iq_path), 'sha256': hashlib.sha256(raw).hexdigest()}
    t = tone_build(iq, drc_gain, envlv)
    off, g0, n_off, d = t['drc']
    on, g1, n_on, _ = t['drc-on']
    lu = t['lut3d']
    files = {
        'drc.yaml': drc_emit_yaml(off, False, g0, d['IIR_frame'], meta, n_off),
        'drc-on.yaml': drc_emit_yaml(on, True, g1, d['IIR_frame'], meta, n_on),
        'dehaze.yaml': dehaze_emit_yaml(t['dehaze'], False, meta),
        'dehaze-on.yaml': dehaze_emit_yaml(t['dehaze-on'], True, meta),
        'lut3d-identity.yaml': lut3d_emit_yaml('identity', lu['identity'], meta),
        'lut3d-iq-look.yaml': lut3d_emit_yaml('iq-look', lu['look'], meta, lu['look_name']),
        'lut3d-rbswap.yaml': lut3d_emit_yaml('rbswap', lu['rbswap'], meta),
        'tone-info.txt': tone_info(t, drc_gain, envlv),
    }
    os.makedirs(out_dir, exist_ok=True)
    for fn in TONE_FILES:
        with open(os.path.join(out_dir, fn), 'w') as f:
            f.write(files[fn])
    return files


# Embedded imx708 numbers for --selftest (IQ sha256 405f0369..., and the
# 25-vector of libcamera src/ipa/rkisp2/data/imx708.yaml at e17a8882).
AE_ST_GRID = [
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 2, 2, 2, 2, 3, 2, 2, 2, 2, 1, 1, 1,
    1, 1, 1, 2, 2, 2, 2, 3, 2, 2, 2, 2, 1, 1, 1,
    1, 1, 1, 2, 2, 3, 3, 4, 3, 3, 2, 2, 1, 1, 1,
    1, 1, 1, 2, 2, 3, 3, 4, 3, 3, 2, 2, 1, 1, 1,
    1, 1, 2, 3, 3, 4, 4, 5, 4, 4, 3, 3, 2, 1, 1,
    1, 1, 1, 2, 2, 3, 3, 4, 3, 3, 2, 2, 1, 1, 1,
    1, 1, 1, 2, 2, 3, 3, 4, 3, 3, 2, 2, 1, 1, 1,
    1, 1, 1, 2, 2, 2, 2, 3, 2, 2, 2, 2, 1, 1, 1,
    1, 1, 1, 2, 2, 2, 2, 3, 2, 2, 2, 2, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
]
AE_ST_LITE = [0, 0, 0, 0, 0, 0, 6, 8, 6, 0, 0, 8, 16, 8, 0, 0, 6, 8, 6, 0, 0, 0, 0, 0, 0]
AE_ST_ROUTE = {'TimeDot': [0, 0.01, 0.01, 0.02, 0.03, 0.03], 'GainDot': [1, 1, 4, 8, 15.5, 64],
               'IspDGainDot': [1, 1, 1, 1, 1, 2]}
AE_ST_SETPOINT = {'ExpLevel': [0, 0.06, 0.15, 0.5, 0.9, 1], 'DySetpoint': [40, 40, 40, 35, 35, 35]}


# Embedded imx708 numbers for --tone --selftest (IQ sha256 405f0369...):
# ALut3D "Normal" entries 720..728 (b = 8, g = 8, r = 0..8) and 0..8.
TONE_ST_LOOK_END = [(695, 4095, 1023), (695, 4095, 1023), (703, 4095, 1023), (725, 4095, 1023),
                    (761, 4095, 1023), (811, 4095, 1023), (874, 4095, 1023), (946, 4095, 1023),
                    (1023, 4095, 1023)]
TONE_ST_LOOK_START = [(0, 0, 0), (20, 0, 0), (205, 0, 0), (415, 1, 0), (626, 0, 0), (829, 1, 0),
                      (1023, 1, 0), (1023, 637, 159), (1023, 1771, 443)]
TONE_ST_DRC = {'DrcTuningPara': {
    'Enable': 0,
    'DrcGain': {'EnvLv': [0, 0.5, 1], 'DrcGain': [1, 1, 1], 'Alpha': [0.2, 0.2, 0.2],
                'Clip': [16, 16, 16]},
    'HiLight': {'EnvLv': [0, 0.5, 1], 'Strength': [1, 1, 1]},
    'LocalSetting': {'LocalData': {'EnvLv': [0, 0.5, 1], 'LocalWeit': [1, 1, 1],
                                   'LocalAutoEnable': [1, 1, 1],
                                   'LocalAutoWeit': [0.037477] * 3,
                                   'GlobalContrast': [0, 0, 0], 'LoLitContrast': [0, 0, 0]},
                     'curPixWeit': 0.376471, 'preFrameWeit': 1, 'Range_force_sgm': 0,
                     'Range_sgm_cur': 0.125015, 'Range_sgm_pre': 0.125015,
                     'Space_sgm_cur': 4068, 'Space_sgm_pre': 3968},
    'CompressSetting': {'Mode': 'COMPRESS_AUTO', 'Manual_curve': [0] * 17},
    'Scale_y': [0, 2, 20, 76, 193, 381, 631, 772, 919, 1066, 1211, 1479, 1700, 1863, 1968,
                2024, 2048],
    'ByPassThr': 0, 'Edge_Weit': 0.0627451, 'OutPutLongFrame': 0, 'IIR_frame': 16,
    'Tolerance': 0, 'damp': 0.9}}


def tone_golden(iq_path, golden, check):
    """Regenerate the stage-5 and --ae outputs without --tone in a temp dir
    and compare them byte for byte with the golden dir."""
    import subprocess
    import tempfile
    me = os.path.abspath(__file__)
    with tempfile.TemporaryDirectory() as tmp:
        runs = (('s5', []), ('fk', ['--full-kernels']), ('ae', ['--ae']))
        for d, extra in runs:
            rc = subprocess.call([sys.executable, '-I', me, '--iq', iq_path, '--out',
                                  os.path.join(tmp, d)] + extra, stdout=subprocess.DEVNULL)
            check('golden: run %s exits 0' % (d if extra else 'default'), rc == 0)
        pairs = [('s5/luma_noise_reduction.yaml', 'luma_noise_reduction.yaml'),
                 ('s5/chroma_noise_reduction.yaml', 'chroma_noise_reduction.yaml'),
                 ('s5/sharpen.yaml', 'sharpen.yaml'),
                 ('fk/sharpen.yaml', 'sharpen-full-kernels.yaml'),
                 ('ae/ae_weights.yaml', 'ae_weights.yaml'),
                 ('ae/agc-info.txt', 'agc-info.txt')]
        for a, b in pairs:
            gb = os.path.join(golden, b)
            ok = os.path.exists(gb) and open(os.path.join(tmp, a), 'rb').read() == open(gb, 'rb').read()
            check('golden: %s byte-identical' % b, ok)
        # midpoint-report.txt: the golden file has a hand-appended section
        # after the generated lines.
        gen = open(os.path.join(tmp, 's5', 'midpoint-report.txt'), 'rb').read()
        gr = os.path.join(golden, 'midpoint-report.txt')
        check('golden: midpoint-report.txt generated lines identical',
              os.path.exists(gr) and open(gr, 'rb').read().startswith(gen))


def tone_selftest(check, iq_path, golden):
    # DRC
    env = EnvLv(None)
    d = drc_dyn(TONE_ST_DRC, env)
    r1, g1, n1 = drc_regs(d)
    check('DRC compres_scl 6144 at G=1', r1['compres_scl'] == 6144)
    check('DRC min_ogain 32768 at G=1', r1['min_ogain'] == 32768)
    check('DRC gain_y all 1024 at G=1', r1['gain_y'] == [1024] * 17)
    check('DRC position 4096, delta_scalein 64', r1['position'] == 4096 and
          r1['delta_scalein'] == 64)
    check('DRC weig_maxl 16, weig_bilat 16, bilat_soft_thd 614',
          (r1['weig_maxl'], r1['weig_bilat'], r1['bilat_soft_thd']) == (16, 16, 614))
    check('DRC weicur_pix 96, edge_scl 16, range_sgm_inv0/1 1024',
          (r1['weicur_pix'], r1['edge_scl'], r1['range_sgm_inv0'], r1['range_sgm_inv1']) ==
          (96, 16, 1024, 1024))
    check('DRC weipre_frame 256.5 clamped to 255 and flagged',
          r1['weipre_frame'] == 255 and any('overflows u8' in n for n in n1))
    check('DRC iir_weight ramp 0, 32, 43 .. 60 (IPA rule, rkaiq formula)',
          [ci(f32(f32(fdiv(f32(n - 1.0), float(n))) * 64.0) + 0.5) for n in
           [min(f + 1, 16) for f in range(17)]][:3] == [0, 32, 43] and
          ci(f32(f32(15.0 / 16.0) * 64.0) + 0.5) == 60)
    check('DRC compres_y starts at 0, monotonic, ends <= 8192',
          r1['compres_y'][0] == 0 and r1['compres_y'][-1] <= 8192 and
          all(b >= a for a, b in zip(r1['compres_y'], r1['compres_y'][1:])))
    r2, g2, _ = drc_regs(d, 2.0)
    check('DRC gain_y monotonic increasing at G=2, 1024*2^0.8 .. 2048',
          all(b > a for a, b in zip(r2['gain_y'], r2['gain_y'][1:])) and
          r2['gain_y'][-1] == 2048 and r2['gain_y'][0] == int(1024 * 2 ** 0.8))
    check('DRC G=2: compres_scl 4915, min_ogain 16384',
          (r2['compres_scl'], r2['min_ogain']) == (4915, 16384))
    check('DRC --drc-gain clamps to [1, 8]', drc_regs(d, 20.0)[1] == 8.0 and
          drc_regs(d, 0.5)[1] == 1.0)
    check('DRC flat rows noted', len(env.notes) >= 9 and not env.nonflat)
    bad = json.loads(json.dumps(TONE_ST_DRC))
    bad['DrcTuningPara']['DrcGain']['DrcGain'] = [1, 2, 3]
    try:
        drc_dyn(bad, EnvLv(None))
        check('refuses a non-flat EnvLv row without --envlv', False)
    except SystemExit:
        check('refuses a non-flat EnvLv row without --envlv', True)
    e2 = EnvLv(0.25)
    check('--envlv 0.25 interpolates DrcGain 1..2..3 to 1.5',
          drc_dyn(bad, e2)['DrcGain'] == 1.5 and e2.nonflat)
    try:
        tone_scene({'main_scene': [{'sub_scene': [{'scene_isp30': {'adrc_calib_V2': {}}}]}]})
        check('refuses an IQ with a missing section', False)
    except SystemExit:
        check('refuses an IQ with a missing section', True)
    # Dehaze clip rules (ClipValueV11Duo)
    check('ClipValueV11Duo(0.9, 0, 8) = 230 (wt_max)', ClipValueV11Duo(0.9, 0, 8) == 230)
    check('ClipValueV11Duo(0.1, 0, 10) = 102 (tmax_off)', ClipValueV11Duo(0.1, 0, 10) == 102)
    check('ClipValueV11Duo(0.8, 0, 10) = 819 (tmax_max)', ClipValueV11Duo(0.8, 0, 10) == 819)
    check('ClipValueV11Duo(2.5, 4, 10) = 2560 (enhance_value)',
          ClipValueV11Duo(2.5, 4, 10) == 2560)
    check('ClipValueV11Duo(0.015, 1, 8) = 3 (hist_min)', ClipValueV11Duo(0.015, 1, 8) == 3)
    check('ClipValueV11Duo(300, 8, 0) = 255 (saturates)', ClipValueV11Duo(300, 8, 0) == 255)
    check('ClipValueV11Duo(-1, 8, 0) = 0 (floor)', ClipValueV11Duo(-1, 8, 0) == 0)
    check('ClipValueV11Duo(0.14, 0, 8) = 35 (range_sima)', ClipValueV11Duo(0.14, 0, 8) == 35)
    # 3DLUT
    ident = lut3d_identity()
    check('identity has 729 entries', len(ident) == LUT3D_N)
    check('identity corners (0,0,0) and (1023,4095,1023)',
          ident[0] == (0, 0, 0) and ident[-1] == (1023, 4095, 1023))
    check('identity red fastest: entry 1 = (128,0,0), 9 = (0,512,0), 81 = (0,0,128)',
          ident[1] == (128, 0, 0) and ident[9] == (0, 512, 0) and ident[81] == (0, 0, 128))
    check('identity entry 720 = r 0 at b 8 g 8', ident[720] == (0, 4095, 1023))
    sw = lut3d_rbswap(ident)
    check('rbswap swaps r and b, keeps g', all((a[0], a[1], a[2]) == (b[2], b[1], b[0])
                                               for a, b in zip(sw, ident)))
    look = [(0, 0, 0)] * 720 + TONE_ST_LOOK_END
    check('IQ look orientation (720..728 r ramps, g 4095, b 1023)', lut3d_orientation(look))
    check('orientation check rejects the transposed (blue fastest) order',
          not lut3d_orientation([(1023, 4095, 0)] * 720 + [(e[2], e[1], e[0]) for e in
                                                           TONE_ST_LOOK_END]))
    check('IQ look start in range', all(e[0] <= 1023 and e[1] <= 4095 and e[2] <= 1023
                                        for e in TONE_ST_LOOK_START))
    for what, tab in (('728-entry table', ident[:728]),
                      ('g > 4095', [(0, 4096, 0)] + ident[1:]),
                      ('r > 1023', [(1024, 0, 0)] + ident[1:])):
        try:
            lut3d_check(tab, what)
            check('refuses a %s' % what, False)
        except SystemExit:
            check('refuses a %s' % what, True)
    y = lut3d_emit_yaml('rbswap', sw, {'iq_name': 'x', 'sha256': '0'})
    rows = [l for l in y.splitlines() if l.startswith('        [')]
    check('lut3d yaml 81 lines of 9 entries', len(rows) == 81 and
          all(l.count('[') == 9 for l in rows))
    if iq_path:
        raw = open(iq_path, 'rb').read()
        iq = json.loads(raw)
        t = tone_build(iq, 2.0, None)
        lu = t['lut3d']
        check('IQ: ALut3D look orientation', lut3d_orientation(lu['look']))
        check('IQ: ALut3D look entries 720..728 = embedded', lu['look'][720:] == TONE_ST_LOOK_END)
        check('IQ: MLut3D all zeros (never imported)', lu['mlut_zero'])
        check('IQ: DRC gain_y unity, enable 0', t['drc'][0]['gain_y'] == [1024] * 17 and
              t['drc'][3]['Enable'] == 0)
        dz = t['dehaze']['regs']
        check('IQ: dehaze pass-through enable 1 dc 0 enhance 0 hist 0 hpara 1',
              (t['dehaze']['enable'], dz['dc_en'], dz['enhance_en'], dz['hist_en'],
               dz['hpara_en']) == (1, 0, 0, 0, 1))
        check('IQ: dehaze values (dc_min/max 64/192, wt_max 230, air 200/250, gaus 8,4,2)',
              (dz['dc_min_th'], dz['dc_max_th'], dz['wt_max'], dz['air_min'], dz['air_max'],
               dz['gaus_h']) == (64, 192, 230, 200, 250, [8, 4, 2]))
        don = t['dehaze-on']['regs']
        check('IQ: dehaze-on dc 1 enhance 0 hist 0 cfg_alpha 0',
              (don['dc_en'], don['enhance_en'], don['hist_en'], don['cfg_alpha']) == (1, 0, 0, 0))
        check('IQ: every EnvLv row flat', not t['env'].nonflat)
        if golden:
            tone_golden(iq_path, golden, check)
    else:
        print('SKIP IQ and golden checks (give --iq IQ.json [--golden DIR])')


# ---------------------------------------------------------------------------
# Af (stage 8): af_v30.TuningPara.meascfg_tbl[0] -> struct rkisp2_params_af
# ---------------------------------------------------------------------------

AF_FIELDS = ('gamma_y', 'afm_thres', 'h_fv_thresh', 'v_fv_thresh', 'highlit_thresh',
             'h1iir1_coe', 'h1iir2_coe', 'h2iir1_coe', 'h2iir2_coe', 'v1iir_coe', 'v2iir_coe',
             'v1fir_coe', 'v2fir_coe', 'curve_h', 'curve_v', 'rawaf_sel', 'num_afm_win',
             'gamma_en', 'gaus_en', 'v1_fir_sel', 'hiir_en', 'viir_en', 'accu_8bit_mode',
             'ldg_en', 'h1_fv_mode', 'h2_fv_mode', 'v1_fv_mode', 'v2_fv_mode', 'ae_mode',
             'y_mode', 'afm_var_shift', 'lum_var_shift', 'h1iir_var_shift', 'h2iir_var_shift',
             'v1iir_var_shift', 'v2iir_var_shift')
AF_LEN = {'gamma_y': 17, 'h1iir1_coe': 6, 'h1iir2_coe': 6, 'h2iir1_coe': 6, 'h2iir2_coe': 6,
          'v1iir_coe': 9, 'v2iir_coe': 3, 'v1fir_coe': 3, 'v2fir_coe': 3, 'curve_h': 6,
          'curve_v': 6, 'afm_var_shift': 2, 'lum_var_shift': 2}
AF_COE = ('h1iir1_coe', 'h1iir2_coe', 'h2iir1_coe', 'h2iir2_coe', 'v1iir_coe', 'v2iir_coe',
          'v1fir_coe', 'v2fir_coe')
# Constants of the phase 3 fixture p3_af() (Rockchip's rkisp_demo AF), shared by both variants.
AF_CONST = {'rawaf_sel': 0, 'num_afm_win': 2, 'gamma_en': 1, 'gaus_en': 1, 'hiir_en': 1,
            'viir_en': 1, 'accu_8bit_mode': 1, 'h1_fv_mode': 0, 'h2_fv_mode': 0, 'ae_mode': 0,
            'y_mode': 0, 'afm_var_shift': [0, 1], 'lum_var_shift': [0, 1], 'h1iir_var_shift': 1,
            'h2iir_var_shift': 1, 'v1iir_var_shift': 1, 'v2iir_var_shift': 1}
# p3_af(fix2 = 0) from tools/isp30-fixtures/phase3/fixtures/phase3-blocks.h
# (windows left out: the IPA computes them).
AF_DEMO = dict(AF_CONST, **{
    'gamma_y': [0, 45, 108, 179, 245, 344, 409, 459, 500, 567, 622, 676, 759, 833, 896, 962,
                1023],
    'afm_thres': 4, 'h_fv_thresh': 0, 'v_fv_thresh': 0, 'highlit_thresh': 912,
    'h1iir1_coe': [203, 811, -375, 673, 0, -673], 'h1iir2_coe': [31, 945, -448, 323, 0, -323],
    'h2iir1_coe': [512, 557, -276, 460, 0, -460], 'h2iir2_coe': [100, 870, -399, 191, 0, -191],
    'v1iir_coe': [0, 503, 0, 0, 8, 0, 0, 9, 0], 'v2iir_coe': [483, 28, 28],
    'v1fir_coe': [-1997, 0, 1997], 'v2fir_coe': [-1186, 0, 1186],
    'curve_h': [64, 28, (255 - 28) * 255 // 45, 185, 8, (255 - 8) * 255 // 45],
    'curve_v': [64, 28, (255 - 28) * 255 // 45, 185, 8, (255 - 8) * 255 // 45],
    'v1_fir_sel': 1, 'ldg_en': 0, 'v1_fv_mode': 0, 'v2_fv_mode': 0})


def af_tbl(iq):
    try:
        return scene(iq)['af_v30']['TuningPara']['meascfg_tbl'][0]
    except (KeyError, IndexError, TypeError):
        sys.exit('--af: IQ has no scene_isp30.af_v30.TuningPara.meascfg_tbl[0]')


def af_regs(t):
    """meascfg_tbl[0] -> register values (rkaiq's contrast-AF config for ISP30)."""
    def need(k):
        if k not in t:
            sys.exit('--af: meascfg_tbl[0] has no %s' % k)
        return t[k]
    r = dict(AF_CONST)
    r['gamma_y'] = [int(v) for v in need('gammaY')]
    for k_iq, k in (('afmThres', 'afm_thres'), ('h_fv_thresh', 'h_fv_thresh'),
                    ('v_fv_thresh', 'v_fv_thresh'), ('highlit_thresh', 'highlit_thresh')):
        r[k] = int(need(k_iq))
    for k_iq, k in (('h1_iir1_coe', 'h1iir1_coe'), ('h1_iir2_coe', 'h1iir2_coe'),
                    ('h2_iir1_coe', 'h2iir1_coe'), ('h2_iir2_coe', 'h2iir2_coe'),
                    ('v1_iir_coe', 'v1iir_coe'), ('v2_iir_coe', 'v2iir_coe'),
                    ('v1_fir_coe', 'v1fir_coe'), ('v2_fir_coe', 'v2fir_coe')):
        r[k] = [int(v) for v in need(k_iq)]
    # LDG curve registers: lumth | gain << 8 | gslp << 16 (ho = horizontal, ve = vertical)
    for k, pre in (('curve_h', 'ho'), ('curve_v', 've')):
        r[k] = []
        for sfx in ('l', 'h'):
            r[k] += [int(need('%s_ldg_lumth_%s' % (pre, sfx))),
                     int(need('%s_ldg_gain_%s' % (pre, sfx))),
                     int(need('%s_ldg_gslp_%s' % (pre, sfx)))]
    r['ldg_en'] = int(need('ldg_en'))
    r['v1_fir_sel'] = int(need('v1_fir_sel'))
    r['v1_fv_mode'] = int(need('v1fv_reliable'))
    r['v2_fv_mode'] = int(need('v2fv_reliable'))
    af_check(r)
    return r


def af_check(r):
    for n in AF_FIELDS:
        if n not in r:
            sys.exit('--af: field %s missing' % n)
        if n in AF_LEN and (not isinstance(r[n], list) or len(r[n]) != AF_LEN[n]):
            sys.exit('--af: %s needs %d values' % (n, AF_LEN[n]))
    if any(not 0 <= v <= 1023 for v in r['gamma_y']):
        sys.exit('--af: gammaY outside 0..1023')
    for n in AF_COE:
        if any(not -2047 <= v <= 2047 for v in r[n]):
            sys.exit('--af: %s outside the 12-bit range -2047..2047' % n)
    for n in ('afm_thres', 'h_fv_thresh', 'v_fv_thresh', 'highlit_thresh'):
        if not 0 <= r[n] <= 65535:
            sys.exit('--af: %s outside 0..65535' % n)
    for n in ('curve_h', 'curve_v'):
        for i in range(0, 6, 3):
            lu, g, sl = r[n][i:i + 3]
            if not (0 <= lu <= 255 and 0 <= g <= 255 and 0 <= sl <= 65535):
                sys.exit('--af: %s outside lumth/gain 8 bit, gslp 16 bit' % n)
    if r['ae_mode'] != 0:
        sys.exit('--af: aeMode must stay 0 (AF-AE steals RAWAE3 from Agc)')


def af_emit_yaml(r, variant, meta):
    L = ['# Generated by tools/rkaiq-iq-to-yaml.py --af (rk3588-cameras). Do not edit by hand.',
         '# Source IQ: %s' % meta['iq_name'],
         '#   sha256 %s' % meta['sha256'],
         '# Af measure, RAWAF (struct rkisp2_params_af, camelCase), variant %s' % variant]
    if variant == 'demo':
        L += ['#   demo: phase 3 p3_af() values (Rockchip rkisp_demo AF filters, ldgEn 0,',
              '#     thresholds 0), the board-PASS fallback. Not from the IQ.']
    else:
        L += ['#   rkaiq: scene_isp30.af_v30.TuningPara.meascfg_tbl[0] (contrast AF, ISP30).']
    L += ['#   curveH/curveV: lumth, gain, gslp of the low and the high luma point.',
          '#   Not stored: the windows (the IPA: window A = the sink minus 16 px, window B =',
          '#   the metering ROI). aeMode 0: AF-AE would steal RAWAE3 from Agc.',
          '#   Lens map, ranges, speeds, settleUs are not in the IQ (separate Af keys).',
          '  - Af:                            # RAWAF',
          '      measure:']
    for n in AF_FIELDS:
        L.append('        %s: %s' % (camel(n), yfmt(r[n])))
    return '\n'.join(L) + '\n'


def af_write(iq, raw, iq_path, out_dir, variant):
    meta = {'iq_name': os.path.basename(iq_path), 'sha256': hashlib.sha256(raw).hexdigest()}
    r = AF_DEMO if variant == 'demo' else af_regs(af_tbl(iq))
    fn = 'af-demo.yaml' if variant == 'demo' else 'af.yaml'
    txt = af_emit_yaml(r, variant, meta)
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, fn), 'w') as f:
        f.write(txt)
    return fn, txt


# IQ numbers for --af --selftest (IQ sha256 405f0369..., meascfg_tbl[0]).
AF_ST_TBL = {
    'tbl_idx': 0, 'afmThres': 4,
    'gammaY': [0, 45, 108, 179, 245, 344, 409, 459, 500, 567, 622, 676, 759, 833, 896, 962, 1023],
    'v1fv_reliable': 0, 'v2fv_reliable': 0, 'v1_fir_sel': 1,
    'v1_iir_coe': [0, 503, 0, 0, 8, 0, 0, 9, 0], 'v1_fir_coe': [-480, 0, 480],
    'v2_iir_coe': [-281, 653, 167], 'v2_fir_coe': [-353, 0, 353],
    'h1_iir1_coe': [205, 713, -328, 566, 0, -566], 'h1_iir2_coe': [37, 920, -429, 581, 0, -581],
    'h2_iir1_coe': [268, 538, -305, 449, 0, -449], 'h2_iir2_coe': [79, 821, -388, 410, 0, -410],
    'ldg_en': 1,
    've_ldg_lumth_l': 64, 've_ldg_gain_l': 28, 've_ldg_gslp_l': 1286,
    've_ldg_lumth_h': 185, 've_ldg_gain_h': 8, 've_ldg_gslp_h': 1400,
    'ho_ldg_lumth_l': 64, 'ho_ldg_gain_l': 28, 'ho_ldg_gslp_l': 1286,
    'ho_ldg_lumth_h': 185, 'ho_ldg_gain_h': 8, 'ho_ldg_gslp_h': 1400,
    'v_fv_thresh': 32, 'h_fv_thresh': 32, 'highlit_thresh': 912}


def af_fixture_dump():
    """Build the real p3_af() with cc and return its fields as a dict, or None if it cannot
    be built here (no cc, or no linux/ headers, e.g. on macOS)."""
    import subprocess
    import tempfile
    here = os.path.dirname(os.path.abspath(__file__))
    inc = os.path.join(here, 'isp30-fixtures', 'phase3', 'fixtures')
    uapi = os.path.join(here, 'isp30-fixtures', 'phase6', 'uapi')
    if not os.path.exists(os.path.join(inc, 'phase3-blocks.h')):
        return None
    body = []
    for n in AF_FIELDS:
        if n in ('curve_h', 'curve_v'):
            body.append('printf("%s="); for (i = 0; i < 2; i++) printf("%%s%%d,%%d,%%d", i ? "," : "", '
                        '(int)b->%s[i].lumth, (int)b->%s[i].gain, (int)b->%s[i].gslp); printf("\\n");'
                        % (n, n, n, n))
        elif n in AF_LEN:
            body.append('printf("%s="); for (i = 0; i < %d; i++) printf("%%s%%d", i ? "," : "", '
                        '(int)b->%s[i]); printf("\\n");' % (n, AF_LEN[n], n))
        else:
            body.append('printf("%s=%%d\\n", (int)b->%s);' % (n, n))
    src = ('#include <stdio.h>\n#include <linux/types.h>\n'
           '#include <linux/media/v4l2-isp.h>\n#include <linux/media/rockchip/rkisp2-config.h>\n'
           '#include "phase3-blocks.h"\nint main(void) { static union p3_block u; int i;\n'
           'struct rkisp2_params_af *b = &u.af;\np3_af(b, 0, 1920, 1080);\n' +
           '\n'.join(body) + '\nreturn 0; }\n')
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, 'dump.c')
        with open(c, 'w') as f:
            f.write(src)
        try:
            subprocess.run([os.environ.get('CC', 'cc'), '-w', '-I' + uapi, '-I' + inc, '-o',
                            os.path.join(d, 'dump'), c], check=True, capture_output=True)
            out = subprocess.run([os.path.join(d, 'dump')], check=True, capture_output=True,
                                 text=True).stdout
        except (OSError, subprocess.CalledProcessError):
            return None
    res = {}
    for line in out.splitlines():
        k, v = line.split('=', 1)
        vals = [int(x) for x in v.split(',')]
        res[k] = vals if k in AF_LEN else vals[0]
    return res


def af_selftest(check, iq_path):
    r = af_regs(AF_ST_TBL)
    check('IQ: gamma 17 points, 0 .. 1023', len(r['gamma_y']) == 17 and r['gamma_y'][0] == 0 and
          r['gamma_y'][16] == 1023 and r['gamma_y'][5] == 344)
    check('IQ: afmThres 4, h/v_fv_thresh 32/32, highlit 912',
          (r['afm_thres'], r['h_fv_thresh'], r['v_fv_thresh'], r['highlit_thresh']) ==
          (4, 32, 32, 912))
    check('IQ: H1 IIR1/IIR2 205,713,-328,566,0,-566 / 37,920,-429,581,0,-581',
          r['h1iir1_coe'] == [205, 713, -328, 566, 0, -566] and
          r['h1iir2_coe'] == [37, 920, -429, 581, 0, -581])
    check('IQ: H2 IIR1/IIR2 268,538,-305,449,0,-449 / 79,821,-388,410,0,-410',
          r['h2iir1_coe'] == [268, 538, -305, 449, 0, -449] and
          r['h2iir2_coe'] == [79, 821, -388, 410, 0, -410])
    check('IQ: V1 IIR 9 taps (503, 8, 9 at 1, 4, 7), V2 IIR -281,653,167',
          r['v1iir_coe'] == [0, 503, 0, 0, 8, 0, 0, 9, 0] and r['v2iir_coe'] == [-281, 653, 167])
    check('IQ: V1 FIR -480,0,480, V2 FIR -353,0,353',
          r['v1fir_coe'] == [-480, 0, 480] and r['v2fir_coe'] == [-353, 0, 353])
    check('IQ: LDG curves 64,28,1286 / 185,8,1400 (H and V)',
          r['curve_h'] == [64, 28, 1286, 185, 8, 1400] and r['curve_v'] == r['curve_h'])
    check('IQ: ldgEn 1, v1FirSel 1, v1/v2FvMode 0 (fv_reliable 0), h1/h2FvMode 0',
          (r['ldg_en'], r['v1_fir_sel'], r['v1_fv_mode'], r['v2_fv_mode'], r['h1_fv_mode'],
           r['h2_fv_mode']) == (1, 1, 0, 0, 0, 0))
    check('constants: rawafSel 0, 2 windows, gamma/gaus/hiir/viir/accu8 on, aeMode 0, yMode 0',
          (r['rawaf_sel'], r['num_afm_win'], r['gamma_en'], r['gaus_en'], r['hiir_en'],
           r['viir_en'], r['accu_8bit_mode'], r['ae_mode'], r['y_mode']) ==
          (0, 2, 1, 1, 1, 1, 1, 0, 0))
    check('constants: shifts afm 0,1 lum 0,1, h1/h2/v1/v2 iir 1',
          (r['afm_var_shift'], r['lum_var_shift'], r['h1iir_var_shift'], r['h2iir_var_shift'],
           r['v1iir_var_shift'], r['v2iir_var_shift']) == ([0, 1], [0, 1], 1, 1, 1, 1))
    meta = {'iq_name': 'x', 'sha256': '0'}
    txt = af_emit_yaml(r, 'iq', meta)
    keys = [l.split(':')[0] for l in txt.splitlines() if l.startswith('        ')]
    check('yaml: Af / measure, one camelCase key per field',
          '  - Af:' in txt and '      measure:' in txt and len(keys) == len(AF_FIELDS) and
          '        accu8bitMode: 1' in txt and '        curveH: [ 64, 28, 1286, 185, 8, 1400 ]' in txt)
    check('demo yaml keys == iq yaml keys', keys == [
        l.split(':')[0] for l in af_emit_yaml(AF_DEMO, 'demo', meta).splitlines()
        if l.startswith('        ')])
    try:
        af_check(AF_DEMO)
        check('demo passes the range checks', True)
    except SystemExit:
        check('demo passes the range checks', False)
    for name, bad in (('a coefficient outside 12 bit', dict(AF_ST_TBL, h1_iir1_coe=[2048, 0, 0, 0, 0, 0])),
                      ('a missing field', {k: v for k, v in AF_ST_TBL.items() if k != 'gammaY'})):
        try:
            af_regs(bad)
            check('refuses ' + name, False)
        except SystemExit:
            check('refuses ' + name, True)
    fx = af_fixture_dump()
    if fx is None:
        print('SKIP demo == p3_af() (no cc / linux headers here; run on the Linux VM)')
    else:
        diff = [n for n in AF_FIELDS if fx.get(n) != AF_DEMO[n]]
        check('demo variant == phase3-blocks.h p3_af(fix2 = 0), %d fields%s'
              % (len(AF_FIELDS), ' DIFF ' + ','.join(diff) if diff else ''), not diff)
    if iq_path:
        check('IQ file: meascfg_tbl[0] gives the embedded values',
              af_regs(af_tbl(json.load(open(iq_path)))) == r)


# ---------------------------------------------------------------------------
# --defaults: GIC, BAYNR/BAY3D, LSC, CCM, AWB colour gains and gamma
# ---------------------------------------------------------------------------
#
# rkaiq sources (branch merge-rkaiq-2026_09_08, values and interfaces only):
#   GIC   algos/agic/rk_aiq_algo_agic_v2.cpp AgicProcessV21 + AgicGetProcResultV21
#   BAYNR algos/abayer2dnr2/rk_aiq_abayer2dnr_algo_bayernr_v2.cpp
#         bayer2dnr_init_params_json_V2 + select_params_by_ISO_V2 + fix_transfer_V2
#   BAY3D algos/abayertnr2/rk_aiq_abayertnr_algo_bayertnr_v2.cpp
#         bayertnr_init_params_json_V2 + select_params_by_ISO_V2 + fix_transfer_V2
#   GOC   algos/agamma/rk_aiq_agamma_algo_v11.cpp (49 points, log, finalx4_dense_en)
#   LSC   lsc_v2 tbl.tableAll (17x17 register gains, 1024 = 1.0)
#   CCM   ccm_calib TuningPara.matrixAll, AWB wb_v21 lightSources standardGainValue
#
# rkaiq selects LSC/CCM/AWB data by illuminant (closest awbGain); the libcamera
# Lsc, Ccm and Awb algorithms interpolate by colour temperature instead, so
# each IQ illuminant is put at its standard CIE/industry colour temperature:
DEF_ILL_CT = {'HZ': 2300, 'A': 2856, 'TL84': 4000, 'CWF': 4150,
              'D50': 5003, 'D65': 6504, 'D75': 7504}

GIC_FIELDS = ['min_grad_thr_dark2', 'min_grad_thr_dark1', 'min_busy_thre', 'dark_thre',
              'max_cor_v_both', 'dark_thre_hi', 'max_cor_v', 'min_grad_thr2', 'min_grad_thr1',
              'noise_base', 'diff_clip', 'kgrad2_dark', 'kgrad1_dark', 'strength_global_fix',
              'dark_thre_step', 'kgrad2', 'kgrad1', 'gb_thre', 'gr_ratio', 'noise_scale']
GIC_RANGE = {'min_grad_thr_dark2': 0x3ff, 'min_grad_thr_dark1': 0x3ff, 'min_busy_thre': 0x3ff,
             'dark_thre': 0x7ff, 'max_cor_v_both': 0x3ff, 'dark_thre_hi': 0x7ff,
             'max_cor_v': 0x3ff, 'min_grad_thr2': 0x3ff, 'min_grad_thr1': 0x3ff,
             'noise_base': 0xfff, 'diff_clip': 0xffff, 'kgrad2_dark': 0xf, 'kgrad1_dark': 0xf,
             'strength_global_fix': 0xff, 'dark_thre_step': 0xf, 'kgrad2': 0xf, 'kgrad1': 0xf,
             'gb_thre': 0xf, 'gr_ratio': 0x3, 'noise_scale': 0x7f}


def _log2r(v):
    """(int)(log(double(v)) / log(2.0) + 0.5f)"""
    return ci(math.log(float(v)) / math.log(2.0) + 0.5)


def gic_regs(db, raw_bits=10):
    """agic v2 at the IQ's ISO rows; refused unless every row is the same (then the
    register set is gain independent). The imx708 sensor is 10 bit: mulBit 1."""
    t = db['GicTuningPara']
    d = t['GicData']
    keys = [k for k in d if not k.endswith('_len') and k != 'ISO']
    flat = all(len(set(d[k])) == 1 for k in keys)
    if not flat:
        sys.exit('agic_calib_v21: GicData rows differ by ISO; not supported')
    p = {k: d[k][0] for k in keys}
    mul = 1 << (raw_bits - 10) if raw_bits > 10 else 1
    r = {}
    r['min_grad_thr_dark2'] = p['min_grad_thr_dark2'] * mul
    r['min_grad_thr_dark1'] = p['min_grad_thr_dark1'] * mul
    r['min_busy_thre'] = p['min_busy_thre'] * mul
    r['dark_thre'] = p['dark_thre'] * mul
    r['max_cor_v_both'] = p['maxCorVboth'] * mul
    r['dark_thre_hi'] = p['dark_threHi'] * mul
    r['kgrad2_dark'] = _log2r(p['k_grad2_dark'])
    r['kgrad1_dark'] = _log2r(p['k_grad1_dark'])
    s = ci(f32(p['globalStrength']) * (1 << 7))
    r['strength_global_fix'] = 7 + 1 if s > (1 << 7) - 1 else _log2r((1 << 7) - s)
    r['dark_thre_step'] = _log2r(r['dark_thre_hi'] - r['dark_thre'])
    r['kgrad2'] = _log2r(p['k_grad2'])
    r['kgrad1'] = _log2r(p['k_grad1'])
    r['gb_thre'] = _log2r(p['gb_thre'] * mul)
    r['max_cor_v'] = p['maxCorV'] * mul
    r['min_grad_thr1'] = p['min_grad_thr1'] * mul
    r['min_grad_thr2'] = p['min_grad_thr2'] * mul
    r['gr_ratio'] = t['gr_ration']
    r['noise_scale'] = p['NoiseScale']
    r['noise_base'] = p['NoiseBase'] * mul
    r['diff_clip'] = p['diff_clip']
    luma = [0, 128, 256, 384, 512, 640, 768, 896, 1024, 1536, 2048, 2560, 3072, 3584, 4096]
    sig = []
    for a in luma:
        n = f32(f32(p['noiseCurve_0']) * f32(math.sqrt(a)) + f32(p['noiseCurve_1']))
        sig.append(ci(f32(max(n, 0.0)) * (1 << 7)))
    r['sigma_y'] = sig
    # the swaps at the end of AgicGetProcResultV21
    for a, b in (('kgrad2_dark', 'kgrad2'), ('min_grad_thr_dark1', 'min_grad_thr1'),
                 ('min_grad_thr_dark2', 'min_grad_thr2'), ('dark_thre_hi', 'dark_thre')):
        if r[a] < r[b]:
            r[a], r[b] = r[b], r[a]
    for k, hi in GIC_RANGE.items():
        if not 0 <= r[k] <= hi:
            sys.exit('GIC %s = %d out of range' % (k, r[k]))
    return r, t['enable']


def bnr_rows(iq, snr='LSNR', max_gain=256.0):
    """BAYNR + BAY3D register rows at the IQ ISO rows (gain = ISO / 50), strength 1."""
    sc = scene(iq)
    b2 = sc['bayer2dnr_v2']
    bt = sc['bayertnr_v2']
    c2 = b2['CalibPara']['Setting'][setting_idx(b2['CalibPara']['Setting'], snr)]['Calib_ISO']
    t2 = b2['TuningPara']['Setting'][setting_idx(b2['TuningPara']['Setting'], snr)]['Tuning_ISO']
    ct = bt['CalibPara']['Setting'][setting_idx(bt['CalibPara']['Setting'], snr)]['Calib_ISO']
    tt = bt['TuningPara']['Setting'][setting_idx(bt['TuningPara']['Setting'], snr)]['Tuning_ISO']
    isos = [r['iso'] for r in tt]
    if [r['iso'] for r in t2] != isos or [r['iso'] for r in c2] != isos or \
            [r['iso'] for r in ct] != isos:
        sys.exit('bayer2dnr_v2 / bayertnr_v2 ISO rows differ')
    lp = ct[0]['lumapoint']
    for r in ct + c2:
        if r['lumapoint'] != lp or r.get('lumapoint2', lp) != lp:
            sys.exit('bayer NR luma points differ between rows')
    rows = []
    for i, iso in enumerate(isos):
        gain = iso / ISO_PER_GAIN
        if gain > max_gain:
            break
        a, b, c, t = c2[i], t2[i], ct[i], tt[i]
        fs = f32(b['filter_strength'])
        nr = {}
        nr['gaussEn'] = 1 if b['gauss_guide'] != 0 else 0
        nr['softthld'] = clip(ci(f32(fdiv(f32(fdiv(f32(b['ratio']), fs)), 1.0)) * 1024), 0, 0x3ff)
        nr['bltfltStreng'] = clip(ci(f32(fs * 1.0) * (1 << 8)), 0, 0xfff)
        nr['regW1'] = clip(ci(f32(f32(b['weight']) * 1.0) * (1 << 10)), 0, 0x3ff)
        es = min(f32(f32(b['edgesofts']) * 1.0), 16.0)
        w = []
        for y, x in ((2, 2), (2, 0), (1, 1)):    # ypos/xpos[5..7], non-gray mode
            t1 = f32(fdiv(f32(y * y + x * x), f32(2 * es * es)))
            w.append(clip(ci(f32(expf(-t1) * (1 << 10))), 0, 0x3ff))
        nr['weitD'] = w
        nr['sigmaY'] = [clip(ci(f32(v)), 0, 0xffff) for v in a['sigma']]
        d3 = {}
        lo_en, hi_en = t['lo_enable'] > 0.5, t['hi_enable'] > 0.5
        d3['lobypassEn'] = int(not lo_en)
        d3['hibypassEn'] = int(not hi_en)
        d3['hichnsplitEn'] = int(not lo_en)
        d3['hiabsPossel'] = int(not lo_en)
        d3['himedBypassEn'] = int(not t['hi_med_en'] > 0.5)
        d3['higausBypassEn'] = int(not t['hi_gslum_en'] > 0.5)
        d3['lomedBypassEn'] = int(not t['lo_med_en'] > 0.5)
        d3['logaus5BypassEn'] = int(not t['lo_gsbay_en'] > 0.5)
        d3['logaus3BypassEn'] = int(not t['lo_gslum_en'] > 0.5)
        d3['softwgt'] = clip(ci(f32(t['soft_threshold_ratio']) * (1 << 10)), 0, 0x3ff)
        d3['hidifTh'] = clip(ci(f32(t['hidif_th'])), 0, 0xffff)
        d3['glbpk2'] = clip(int(t['global_pksq']), 0, 0xfffffff)
        d3['wgtlmt'] = clip(ci(f32(1.0 - f32(t['clipwgt'])) * (1 << 10)), 0, 0x3ff)
        d3['wgtratio'] = clip(ci(f32(t['hi_wgt_comp']) * (1 << 10)), 0, 0x3ff) if hi_en else 0
        d3['sig0Y'] = [clip(ci(f32(v)), 0, 0x3fff) for v in c['sigma']]
        hs, ls = f32(t['hi_filter_strength']), f32(t['lo_filter_strength'])
        d3['sig1Y'] = [clip(ci(f32(f32(f32(v) * hs) * 1.0)), 0, (1 << 14) - 1) for v in c['hi_sigma']]
        d3['sig2Y'] = [clip(ci(f32(f32(f32(v) * ls) * 1.0)), 0, (1 << 10) - 1) for v in c['lo_sigma']]
        rows.append({'gain': gain, 'iso': iso, 'baynr': nr, 'bay3d': d3})
    return lp, rows, b2['TuningPara']['enable'], bt['TuningPara']['enable']


def goc_curve(iq):
    g = scene(iq)['agamma_calib_V30']['GammaTuningPara']
    cur = [clip(int(v), 0, 4095) for v in g['Gamma_curve']]
    if len(cur) != 49:
        sys.exit('agamma_calib_V30: expected 49 points, got %d' % len(cur))
    return cur, g['Gamma_en'], g['Gamma_out_offset']


def lsc_sets(iq, vig=100):
    l = scene(iq)['lsc_v2']
    res = l['common']['resolutionAll'][0]
    xs, ys = res['lsc_sect_size_x'], res['lsc_sect_size_y']
    w, h = (int(v) for v in res['name'].split('x'))
    if len(xs) != 16 or len(ys) != 16 or sum(xs) != w or sum(ys) != h:
        sys.exit('lsc_v2 sector sizes do not cover %s' % res['name'])
    sets = []
    for t in l['tbl']['tableAll']:
        if t['resolution'] != res['name'] or t['vignetting'] != vig:
            continue
        ill = t['illumination']
        if ill not in DEF_ILL_CT:
            sys.exit('lsc_v2: no colour temperature for illuminant %s' % ill)
        comp = {}
        for k, n in (('r', 'lsc_samples_red'), ('gr', 'lsc_samples_greenR'),
                     ('gb', 'lsc_samples_greenB'), ('b', 'lsc_samples_blue')):
            v = [int(x) for x in t[n]['uCoeff']]
            if len(v) != 289 or not all(0 <= x <= 0x1fff for x in v):
                sys.exit('lsc_v2 %s %s: bad table' % (t['name'], n))
            comp[k] = v
        sets.append((DEF_ILL_CT[ill], t['name'], comp))
    sets.sort()
    return [x / w for x in xs], [y / h for y in ys], sets, l['common']['enable'], res['name']


def ccm_sets(iq, sat=100):
    m = scene(iq)['ccm_calib']['TuningPara']['matrixAll']
    out = []
    for e in m:
        if e['saturation'] != sat:
            continue
        out.append((DEF_ILL_CT[e['illumination']], e['name'], e['ccMatrix'], e['ccOffsets']))
    out.sort()
    return out


def awb_gains(iq):
    out = []
    for ls in scene(iq)['wb_v21']['autoPara']['lightSources']:
        g = ls['standardGainValue']   # [R, Gr, Gb, B]
        out.append((DEF_ILL_CT[ls['name']], ls['name'], g[0], g[3]))
    out.sort()
    return out


def _yl(v):
    return '[ ' + ', '.join(str(x) for x in v) + ' ]'


# CAC (ISP30 cac_v10): rkaiq algos/acac/cac_adaptor.cpp Config + OnFrameEvent.
# strength = ROUND_F(strength_table x 128), clipped to 2047; one row because
# the IPA has no ISO interpolation (refused when the IQ rows differ).
def cac_cfg(iq):
    c = scene(iq)['cac_v10']
    sp, rows = c['SettingPara'], c['TuningPara']['SettingByIso']
    keys = ('bypass', 'strength_table')
    if any(tuple(r[k] for k in keys) != tuple(rows[0][k] for k in keys) for r in rows):
        sys.exit('cac_v10: ISO-dependent bypass/strength_table rows are not supported')
    st = [float(v) for v in rows[0]['strength_table']]
    if len(st) != 22 or any(v < 0 for v in st):
        sys.exit('cac_v10: strength_table must be 22 values >= 0')
    return {'enable': int(sp['enable']), 'psf_path': sp.get('psf_path', ''),
            'psf_shift_bits': int(sp['psf_shift_bits']), 'center_en': int(sp['center_en']),
            'center': (int(sp['center_x']), int(sp['center_y'])),
            'bypass': int(rows[0]['bypass']), 'strength': st,
            'regs': [min(ROUND_F(v * 128), 2047) for v in st]}


def defaults_yaml(iq, raw, iq_path):
    meta = 'Source IQ: %s\n#   sha256 %s' % (os.path.basename(iq_path), hashlib.sha256(raw).hexdigest())
    hdr = '# Generated by tools/rkaiq-iq-to-yaml.py --defaults (rk3588-cameras). Do not edit by hand.\n# %s\n' % meta
    files = {}

    r, en = gic_regs(scene(iq)['agic_calib_v21'])
    y = [hdr + '# rkaiq agic v2 (AgicProcessV21 + AgicGetProcResultV21), 10 bit raw, every\n'
         '#   IQ ISO row equal so one register set. The IQ has enable %d; the block is\n'
         '#   kept on (enabled: true) to verify it works.' % en,
         '  - GreenImbalanceCorrection:',
         '      enabled: true',
         '      registers:']
    for k in GIC_FIELDS:
        y.append('        %s: %d' % (camel(k), r[k]))
    y.append('        sigmaY: %s' % _yl(r['sigma_y']))
    files['gic.yaml'] = '\n'.join(y) + '\n'

    lp, rows, en2, en3 = bnr_rows(iq)
    y = [hdr + '# rkaiq bayer2dnr v2 (BAYNR) and bayertnr v2 (BAY3D), Setting LSNR, strength 1,\n'
         '#   register values at the IQ ISO rows, gain = ISO / 50 (rkaiq isoGain).\n'
         '#   IQ enable: bayer2dnr %d, bayertnr %d. The IPA interpolates numbers linearly in\n'
         '#   gain and takes the *En/*Bypass flags from the nearer row (rkaiq: lerp > 0.5).\n'
         '#   HighQuality multiplies BAY3D sig1Y/sig2Y by hqStrength (rkaiq fStrength).' % (en2, en3),
         '  - BayerNoiseReduction:',
         '      enabled: true',
         '      hqStrength: 2.0',
         '      lumaPoints: %s' % _yl(lp),
         '      rows:']
    for row in rows:
        y.append('        - gain: %g               # ISO %d' % (row['gain'], row['iso']))
        for blk in ('baynr', 'bay3d'):
            y.append('          %s:' % blk)
            for k, v in row[blk].items():
                y.append('            %s: %s' % (k, _yl(v) if isinstance(v, list) else v))
    files['bnr.yaml'] = '\n'.join(y) + '\n'

    xs, ys, sets, en, res = lsc_sets(iq)
    y = [hdr + '# rkaiq lsc_v2 %s tables at vignetting 100 (rkaiq at gains 1..4), one per\n'
         '#   IQ illuminant at its colour temperature (%s).\n'
         '#   IQ enable %d.' % (res, ', '.join('%s %d' % (n, c) for n, c in sorted(DEF_ILL_CT.items(), key=lambda x: x[1])), en),
         '  - LensShadingCorrection:',
         '      x-size: %s' % _yl('%g' % v for v in xs),
         '      y-size: %s' % _yl('%g' % v for v in ys),
         '      sets:']
    for ct, name, comp in sets:
        y.append('        - ct: %d                # %s' % (ct, name))
        for k in ('r', 'gr', 'gb', 'b'):
            y.append('          %s: [' % k)
            for i in range(17):
                y.append('               ' + ', '.join(str(v) for v in comp[k][i * 17:(i + 1) * 17]) + ',')
            y.append('             ]')
    files['lsc.yaml'] = '\n'.join(y) + '\n'

    y = [hdr + '# rkaiq ccm_calib matrixAll at saturation 100 (rkaiq at gains 1..4), one per\n'
         '#   illuminant at its colour temperature.',
         '  - Ccm:',
         '      ccms:']
    for ct, name, m, off in ccm_sets(iq):
        y.append('        - ct: %d                # %s' % (ct, name))
        y.append('          offsets: %s' % _yl(int(o) for o in off))
        y.append('          ccm: %s' % _yl('%g' % v for v in m))
    files['ccm.yaml'] = '\n'.join(y) + '\n'

    y = [hdr + '# rkaiq wb_v21 lightSources standardGainValue [R, Gr, Gb, B] -> gains [R, B],\n'
         '#   one per illuminant at its colour temperature (the Awb colourGains curve).',
         '      colourGains:']
    for ct, name, r_, b_ in awb_gains(iq):
        y.append('        - ct: %d                # %s' % (ct, name))
        y.append('          offsets: [ 0, 0, 0 ]')
        y.append('          gains: [ %g, %g ]' % (r_, b_))
    lr = scene(iq)['wb_v21']['autoPara']['limitRange']
    y.append('      # rkaiq wb_v21 autoPara: limitRange min/max R, G, B, Y, lscBypassEnable, blkStatisticsEnable.\n'
             '      #   source awb_meas (the AWB_MEAS block, default) or rawawb (the RAWAWB block).')
    y.append('      source: awb_meas')
    y.append('      rawawb:')
    y.append('        limits:')
    y.append('          min: %s' % _yl([lr['minR'][0], lr['minG'][0], lr['minB'][0], lr['minY'][0]]))
    y.append('          max: %s' % _yl([lr['maxR'][0], lr['maxG'][0], lr['maxB'][0], lr['maxY'][0]]))
    # Not the IQ lscBypassEnable (0): AWB_MEAS measures before LSC and RAWAWB after it
    # unless bypassed; on the board bypass matches AWB_MEAS within 5 % (LSC on: 18 / 23 %).
    y.append('        lscBypass: true')
    y.append('        blockAllPixels: false')
    files['awb.yaml'] = '\n'.join(y) + '\n'

    c = cac_cfg(iq)
    y = [hdr + '# rkaiq cac_v10 (algos/acac/cac_adaptor.cpp): IQ enable %d, psf_path %s.\n'
         '#   strength_table x 128 = registers %s.\n'
         '#   The IQ ships no PSF table for this sensor, so psf is identity (every\n'
         '#   stored tap 0). enabled follows the IQ enable: CAC stalled the readback\n'
         '#   path on the board (validate12, Dec 1), so it stays off until proven;\n'
         '#   validate12 (cac12.py ident) turns it on to test it.'
         % (c['enable'], c['psf_path'] or '-', _yl(c['regs'])),
         '  - ChromaticAberrationCorrection:',
         '      enabled: %s' % ('true' if c['enable'] else 'false'),
         '      bypass: %s' % ('true' if c['bypass'] else 'false'),
         '      psfShiftBits: %d' % c['psf_shift_bits']]
    if c['center_en']:
        y.append('      center: %s' % _yl(c['center']))
    y += ['      strength: %s' % _yl('%g' % v for v in c['strength']),
          '      psf: identity']
    files['cac.yaml'] = '\n'.join(y) + '\n'

    cur, en, off = goc_curve(iq)
    if off != 0:
        sys.exit('agamma_calib_V30: Gamma_out_offset %d not supported' % off)
    files['goc.yaml'] = (hdr + '# rkaiq agamma v11 (ISP30): 49 points, logarithmic segments, last\n'
                         '#   four 512 segments split in eight 256 (finalx4_dense_en). IQ Gamma_en %d.\n'
                         '#   gamma is the nominal Gamma control value; the curve is used while the\n'
                         '#   Gamma control keeps it.\n'
                         '  - GammaOutCorrection:\n      gamma: 2.2\n      curve: %s\n' % (en, _yl(cur)))
    return files


def defaults_selftest(check, iq_path):
    gic = {'GicTuningPara': {'enable': 0, 'gr_ration': 0, 'GicData': {
        'ISO': [50, 100], 'min_busy_thre': [40, 40], 'min_grad_thr1': [16, 16],
        'min_grad_thr2': [8, 8], 'k_grad1': [64, 64], 'k_grad2': [2, 2], 'gb_thre': [32, 32],
        'maxCorV': [10, 10], 'maxCorVboth': [20, 20], 'dark_thre': [120, 120],
        'dark_threHi': [240, 240], 'k_grad1_dark': [64, 64], 'k_grad2_dark': [2, 2],
        'min_grad_thr_dark1': [16, 16], 'min_grad_thr_dark2': [8, 8], 'noiseCurve_0': [0, 0],
        'noiseCurve_1': [0, 0], 'NoiseScale': [0, 0], 'NoiseBase': [0, 0],
        'globalStrength': [1, 1], 'diff_clip': [32767, 32767]}}}
    r, en = gic_regs(gic)
    check('GIC: imx708 IQ registers', [r[k] for k in GIC_FIELDS] ==
          [8, 16, 40, 120, 20, 240, 10, 8, 16, 0, 32767, 1, 6, 8, 7, 1, 6, 5, 0, 0]
          and r['sigma_y'] == [0] * 15 and en == 0)
    g2 = json.loads(json.dumps(gic))
    g2['GicTuningPara']['GicData']['globalStrength'] = [0.5, 0.5]
    check('GIC: globalStrength 0.5 -> log2(128 - 64) = 6', gic_regs(g2)[0]['strength_global_fix'] == 6)
    g2['GicTuningPara']['GicData']['dark_thre'] = [120, 100]
    try:
        gic_regs(g2)
        check('GIC: refuses ISO-dependent rows', False)
    except SystemExit:
        check('GIC: refuses ISO-dependent rows', True)
    check('ISO 50 is gain 1', ISO_PER_GAIN == 50)
    if not iq_path:
        print('SKIP --defaults IQ checks (give --iq)')
        return
    raw = open(iq_path, 'rb').read()
    iq = json.loads(raw)
    lp, rows, _, _ = bnr_rows(iq)
    check('BNR: 9 rows gain 1..256', [x['gain'] for x in rows] == [1, 2, 4, 8, 16, 32, 64, 128, 256])
    r8 = rows[4]  # ISO 800
    check('BNR ISO 800: baynr regW1 1023, bltflt 256, softthld 10, gauss 0',
          (r8['baynr']['regW1'], r8['baynr']['bltfltStreng'], r8['baynr']['softthld'],
           r8['baynr']['gaussEn']) == (1023, 256, 10, 0))
    check('BNR ISO 800: bay3d sig1Y[0] = int(405 x 1.2) = 486, sig2Y[0] = int(32 x 1.2) = 38',
          r8['bay3d']['sig1Y'][0] == 486 and r8['bay3d']['sig2Y'][0] == 38)
    check('BNR ISO 50: lo off -> lobypass/hichnsplit/hiabsPossel 1',
          (rows[0]['bay3d']['lobypassEn'], rows[0]['bay3d']['hichnsplitEn'],
           rows[0]['bay3d']['hiabsPossel'], rows[0]['bay3d']['hibypassEn']) == (1, 1, 1, 0))
    check('BNR ISO 12800: hi off -> hibypass 1, wgtratio 0',
          rows[8]['bay3d']['hibypassEn'] == 1 and rows[8]['bay3d']['wgtratio'] == 0)
    check('BNR: wgtlmt 0x3ff (clipwgt 0)', all(x['bay3d']['wgtlmt'] == 0x3ff for x in rows))
    check('BNR: edgesofts 2 weitD = exp(-1, -0.5, -0.25) x 1024',
          r8['baynr']['weitD'] == [376, 621, 797])
    xs, ys, sets, _, _ = lsc_sets(iq)
    check('LSC: 16 sectors of 1/16, 7 sets', xs == [0.0625] * 16 and ys == [0.0625] * 16
          and len(sets) == 7)
    check('LSC: sets sorted by ct, unique', [s[0] for s in sets] == sorted({s[0] for s in sets}))
    check('LSC: A_100 r[0] 5021', [s for s in sets if s[1].endswith('_A_100')][0][2]['r'][0] == 5021)
    cc = ccm_sets(iq)
    check('CCM: 7 matrices, A_100 row 0 1.4463, 0.1007, -0.547',
          len(cc) == 7 and [c for c in cc if c[1] == 'A_100'][0][2][:3] == [1.4463, 0.1007, -0.547])
    aw = awb_gains(iq)
    check('AWB: 7 gains, D65 2.4634 / 1.7345',
          len(aw) == 7 and [a for a in aw if a[1] == 'D65'][0][2:] == (2.4634, 1.7345))
    cur, en, off = goc_curve(iq)
    check('GOC: 49 points 0..4095, monotonic', len(cur) == 49 and cur[0] == 0 and
          cur[-1] == 4095 and all(b >= a for a, b in zip(cur, cur[1:])))
    files = defaults_yaml(iq, raw, iq_path)
    c = cac_cfg(iq)
    check('CAC: imx708 IQ enable 0, shift 2, no centre, bypass 0, strength 0',
          (c['enable'], c['psf_shift_bits'], c['center_en'], c['bypass']) == (0, 2, 0, 0)
          and c['regs'] == [0] * 22)
    check('yaml: 7 snippets', sorted(files) ==
          ['awb.yaml', 'bnr.yaml', 'cac.yaml', 'ccm.yaml', 'gic.yaml', 'goc.yaml', 'lsc.yaml'])
    check('yaml: cac off (IQ enable 0), identity psf', 'enabled: false' in files['cac.yaml']
          and 'psf: identity' in files['cac.yaml'])
    check('yaml: lsc 7 x 4 tables of 17 rows',
          files['lsc.yaml'].count('\n               ') == 7 * 4 * 17)


DEFAULT_FILES = ('gic.yaml', 'cac.yaml', 'bnr.yaml', 'lsc.yaml', 'ccm.yaml', 'awb.yaml', 'goc.yaml')


def selftest(ae_mode, tone_mode=False, iq_path=None, golden=None, af_mode=False,
             defaults_mode=False):
    fails = []

    def check(name, ok):
        print('%s %s' % ('PASS' if ok else 'FAIL', name))
        if not ok:
            fails.append(name)

    # Common helpers (the stage-5 path)
    check('f32 rounds to binary32', f32(0.1) == struct.unpack('<f', struct.pack('<f', 0.1))[0])
    check('ci truncates toward zero', ci(2.9) == 2 and ci(-2.9) == -2)
    check('camel', camel('sharp_ratio') == 'sharpRatio')

    if ae_mode:
        up = ae_upsample(AE_ST_LITE)
        check('upsample 25 -> 225 length', len(up) == 225)
        check('upsample block sums = 9 x 25-vector',
              ae_block_sums(up) == [9 * v for v in AE_ST_LITE])
        check('upsample keeps the weighted area ratio',
              sum(up) == 9 * sum(AE_ST_LITE))
        check('IQ grid sums to 353', sum(AE_ST_GRID) == 353)
        check('IQ grid peak 5 at row 7 col 7',
              max(AE_ST_GRID) == 5 and AE_ST_GRID.index(5) == 7 * 15 + 7)
        ae = {'CommCtrl': {'AecGridWeight': AE_ST_GRID},
              'LinearAeCtrl': {'Route': AE_ST_ROUTE, 'DySetpoint': AE_ST_SETPOINT}}
        g = dict(ae_grids(ae))
        check('Matrix all 1', g['Matrix'] == [1] * 225)
        check('Spot = centre 3x3', sum(g['Spot']) == 9 and all(
            g['Spot'][r * 15 + c] == 1 for r in range(6, 9) for c in range(6, 9)))
        check('first grid is Matrix (default)', ae_grids(ae)[0][0] == 'Matrix')
        check('CentreWeighted is the IQ grid', g['CentreWeighted'] == AE_ST_GRID)
        t, gn = ae_route(ae, 16.0)
        check('Route times', t == [10000, 10000, 20000, 30000, 30000])
        check('Route gains', gn == [1.0, 4.0, 8.0, 15.5, 16.0])
        check('Route monotonic', all(b >= a for a, b in zip(t, t[1:])) and
              all(b >= a for a, b in zip(gn, gn[1:])))
        lv, sp = ae_setpoint(ae)
        check('DySetpoint 40/255', sp[0] == round(40 / 255, 4) and len(lv) == len(sp))
        y = ae_emit_yaml(ae_grids(ae), {'iq_name': 'x', 'sha256': '0'})
        rows = [l for l in y.splitlines() if l.startswith('          ')]
        check('yaml 3 x 15 rows of 15', len(rows) == 45 and
              all(len(l.split(',')) in (15, 16) for l in rows))
        bad = {'CommCtrl': {'AecGridWeight': [1] * 25}}
        try:
            ae_grids(bad)
            check('refuses a 25-entry AecGridWeight', False)
        except SystemExit:
            check('refuses a 25-entry AecGridWeight', True)

    if tone_mode:
        tone_selftest(check, iq_path, golden)

    if af_mode:
        af_selftest(check, iq_path)

    if defaults_mode:
        defaults_selftest(check, iq_path)

    print('SELFTEST %s (%d failed)' % ('FAIL' if fails else 'PASS', len(fails)))
    return 1 if fails else 0


def default_uapi():
    here = os.path.dirname(os.path.abspath(__file__))
    return os.path.join(here, '..', 'dkms', 'src', 'rkisp2', 'uapi', 'linux', 'media',
                        'rockchip', 'rkisp2-config.h')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--iq', help='rkaiq IQ json (read only)')
    ap.add_argument('--uapi', default=default_uapi(), help='rkisp2-config.h (field names)')
    ap.add_argument('--out', help='output dir for the yaml snippets and midpoint-report.txt')
    ap.add_argument('--snr', default='LSNR', help='Setting SNR_Mode (default LSNR, see header)')
    ap.add_argument('--max-gain', type=float, default=256.0, help='last row gain (ISO / 50)')
    ap.add_argument('--full-kernels', action='store_true',
                    help='SHARP kernels from the IQ static coefficient arrays (not rkaiq-exact)')
    ap.add_argument('--dump-fix', help='comma-separated ISOs: print the rkaiq fix structs as json')
    ap.add_argument('--size', default='0x0', help='WxH for the frame-size fields in --dump-fix')
    ap.add_argument('--ae', action='store_true',
                    help='AE: write ae_weights.yaml (AeMeteringMode) and agc-info.txt instead')
    ap.add_argument('--max-again', type=float, default=16.0,
                    help='--ae: Route gain cap (IMX708 analogue maximum)')
    ap.add_argument('--tone', action='store_true',
                    help='DRC/dehaze/3DLUT: write the --tone snippets and tone-info.txt instead')
    ap.add_argument('--drc-gain', type=float, default=2.0,
                    help='--tone: DrcGain of the opt-in drc-on.yaml (rkaiq range 1..8)')
    ap.add_argument('--envlv', type=float, default=None,
                    help='--tone: EnvLv (0..1) for IQ rows that are not flat (refused otherwise)')
    ap.add_argument('--af', action='store_true',
                    help='Af: write af.yaml (the Af measure register values) instead')
    ap.add_argument('--af-variant', choices=('iq', 'demo'), default='iq',
                    help='--af: iq (default, meascfg_tbl[0]) or demo (p3_af fallback, af-demo.yaml)')
    ap.add_argument('--defaults', action='store_true',
                    help='GIC, BAYNR/BAY3D, LSC, CCM, AWB gains, gamma: write the --defaults snippets')
    ap.add_argument('--golden', help='--tone --selftest: dir of the stage-5/--ae outputs to diff')
    ap.add_argument('--selftest', action='store_true',
                    help='offline checks (add --ae for AE, --tone [--iq IQ --golden DIR] for tone)')
    a = ap.parse_args()

    if sum((a.ae, a.tone, a.af, a.defaults)) > 1:
        ap.error('--ae, --tone, --af and --defaults are separate runs')
    if a.selftest:
        return selftest(a.ae, a.tone, a.iq if (a.tone or a.af or a.defaults) else None, a.golden,
                        a.af, a.defaults)
    if not a.iq:
        ap.error('--iq is required')

    raw = open(a.iq, 'rb').read()
    iq = json.loads(raw)

    if a.defaults:
        if not a.out:
            ap.error('--out is required with --defaults')
        files = defaults_yaml(iq, raw, a.iq)
        os.makedirs(a.out, exist_ok=True)
        for fn in DEFAULT_FILES:
            with open(os.path.join(a.out, fn), 'w') as f:
                f.write(files[fn])
            print('wrote %s' % os.path.join(a.out, fn))
        return 0

    if a.af:
        if not a.out:
            ap.error('--out is required with --af')
        fn, txt = af_write(iq, raw, a.iq, a.out, a.af_variant)
        print('Af %s: %d register fields from %s' % (
            a.af_variant, len(AF_FIELDS),
            'p3_af()' if a.af_variant == 'demo' else 'scene_isp30.af_v30 meascfg_tbl[0]'))
        print('wrote %s' % os.path.join(a.out, fn))
        return 0

    if a.tone:
        if not a.out:
            ap.error('--out is required with --tone')
        if not (DRC_GAIN_MIN <= a.drc_gain <= DRC_GAIN_MAX):
            ap.error('--drc-gain must be in [%g, %g] (rkaiq DRCGAINMIN..DRCGAINMAX)'
                     % (DRC_GAIN_MIN, DRC_GAIN_MAX))
        files = tone_write(iq, raw, a.iq, a.out, a.drc_gain, a.envlv)
        print(files['tone-info.txt'], end='')
        for fn in TONE_FILES:
            print('wrote %s' % os.path.join(a.out, fn))
        return 0

    if a.ae:
        if not a.out:
            ap.error('--out is required with --ae')
        ae = ae_calib(iq)
        meta = {'iq_name': os.path.basename(a.iq), 'sha256': hashlib.sha256(raw).hexdigest()}
        info = ae_info(ae, a.max_again)
        os.makedirs(a.out, exist_ok=True)
        with open(os.path.join(a.out, 'ae_weights.yaml'), 'w') as f:
            f.write(ae_emit_yaml(ae_grids(ae), meta))
        with open(os.path.join(a.out, 'agc-info.txt'), 'w') as f:
            f.write(info)
        print(info, end='')
        print('wrote %s' % os.path.join(a.out, 'ae_weights.yaml'))
        return 0

    model = Model(iq, a.snr, a.full_kernels)

    if a.dump_fix:
        w, h = (int(v) for v in a.size.lower().split('x'))
        out = {}
        for mod in ('ynr', 'cnr', 'sharp'):
            out[mod] = {}
            for iso in (int(v) for v in a.dump_fix.split(',')):
                fx = model.fix(mod, iso, w, h) if mod == 'ynr' else model.fix(mod, iso)
                out[mod][str(iso)] = fx
        json.dump(out, sys.stdout, indent=1, sort_keys=True)
        print()
        return 0

    if not a.out:
        ap.error('--out is required unless --dump-fix is given')
    fields = parse_uapi(a.uapi)
    for mod in fields:     # every non-frame-size uAPI field must have a class and a range
        for n, _, _ in fields[mod]:
            if n not in FRAME_SIZE[mod] and n not in RANGE[mod]:
                sys.exit('no range for %s.%s' % (mod, n))
    iq_isos = [ci(f32(r['iso'])) for r in
               scene(iq)['sharp_v4']['TuningPara']['Setting'][setting_idx(
                   scene(iq)['sharp_v4']['TuningPara']['Setting'], a.snr)]['Tuning_ISO']]
    for k in ('ynr_v3', 'cnr_v2'):
        st = scene(iq)[k]['TuningPara']['Setting']
        other = [ci(f32(r['iso'])) for r in st[setting_idx(st, a.snr)]['Tuning_ISO']]
        if other != iq_isos:
            sys.exit('ISO rows differ between modules: %s' % k)

    report = ['rkaiq-iq-to-yaml midpoint-error report',
              'IQ: %s (sha256 %s)' % (os.path.basename(a.iq), hashlib.sha256(raw).hexdigest()),
              'Setting: %s' % a.snr,
              'Gain mapping: rkaiq ISO = again x dgain x 50, so row gain = ISO / 50.',
              'Kernels: %s' % ('--full-kernels (IQ static kernel_para arrays, NOT rkaiq-exact)'
                               if a.full_kernels else 'rkaiq-exact (centre tap only for this IQ)'),
              'IPA model: linear in gain between rows (round half up, clamp); inverse fields',
              '  1/lerp(1/a,1/b); discrete fields from the nearer row; SHARP pbf/bf sigma_inv',
              '  and sigma_shift by the renormalised sigma-domain rule (yaml header). Checked',
              '  at the geometric mean gain of each row pair against rkaiq',
              '  select_params_by_ISO + fix_transfer at ISO = round(50 x gain), strength 1.0.']
    tables = build_tables(model, fields, iq_isos, a.max_gain, report)
    os.makedirs(a.out, exist_ok=True)
    meta = {'iq_name': os.path.basename(a.iq), 'sha256': hashlib.sha256(raw).hexdigest(),
            'gmin': '%g' % (iq_isos[0] / ISO_PER_GAIN), 'gmax': '%g' % a.max_gain, 'iq_isos': set(iq_isos),
            'full_kernels': a.full_kernels,
            'funcs': {'ynr': 'ynr_select_params_by_ISO_V3 + ynr_fix_transfer_V3',
                      'cnr': 'cnr_select_params_by_ISO_V2 + cnr_fix_transfer_V2',
                      'sharp': 'sharp_select_params_by_ISO_V4 + sharp_fix_transfer_V4'}}
    files = {'ynr': 'luma_noise_reduction.yaml', 'cnr': 'chroma_noise_reduction.yaml',
             'sharp': 'sharpen.yaml'}
    for mod, fn in files.items():
        with open(os.path.join(a.out, fn), 'w') as f:
            f.write(emit_yaml(mod, tables[mod], fields, meta))
    with open(os.path.join(a.out, 'midpoint-report.txt'), 'w') as f:
        f.write('\n'.join(report) + '\n')
    print('\n'.join(report))
    for mod, fn in files.items():
        print('wrote %s (%d rows)' % (os.path.join(a.out, fn), len(tables[mod])))
    return 0


if __name__ == '__main__':
    sys.exit(main())
