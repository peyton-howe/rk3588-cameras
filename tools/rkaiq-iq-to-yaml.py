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

Usage:
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --out DIR [--full-kernels]
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --dump-fix 70,400,1131
  python3 -I tools/rkaiq-iq-to-yaml.py --iq IQ.json --out DIR --ae [--max-again 16]
  python3 -I tools/rkaiq-iq-to-yaml.py --selftest [--ae]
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


def selftest(ae_mode):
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
    ap.add_argument('--selftest', action='store_true', help='offline checks (add --ae for AE)')
    a = ap.parse_args()

    if a.selftest:
        return selftest(a.ae)
    if not a.iq:
        ap.error('--iq is required')

    raw = open(a.iq, 'rb').read()
    iq = json.loads(raw)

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
