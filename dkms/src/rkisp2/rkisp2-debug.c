// SPDX-License-Identifier: (GPL-2.0-or-later OR MIT)
/*
 * Rockchip ISP2 Driver - Base driver
 *
 * Copyright (C) 2019 Collabora, Ltd.
 * Copyright (C) 2026 Ideas on Board Oy.
 *
 * Based on Rockchip ISP2 driver by Rockchip Electronics Co., Ltd.
 * Copyright (C) 2017 Rockchip Electronics Co., Ltd.
 */

#include <linux/debugfs.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/minmax.h>
#include <linux/pm_runtime.h>
#include <linux/seq_file.h>
#include <linux/string.h>

#include "rkisp2-common.h"

struct rkisp2_debug_register {
	u32 reg;
	u32 shd;
	const char * const name;
};

#define RKISP2_DEBUG_REG(name)		{ RKISP2_CIF_##name, 0, #name }
#define RKISP2_DEBUG_SHD_REG(name) { \
	RKISP2_CIF_##name, RKISP2_CIF_##name##_SHD, #name \
}

/* An ISP3X_<name> register, printed without the prefix. */
#define RKISP2_DEBUG_REG3X(name)	{ ISP3X_##name, 0, #name }

/* Register reg of big AE block n (ISP3X_RAWAE_BIG<n>_BASE), "RAWAE_BIG<n>_<reg>". */
#define RKISP2_DEBUG_AEBIG(n, reg) \
	{ ISP3X_RAWAE_BIG##n##_BASE + ISP3X_RAWAE_BIG_##reg, 0, \
	  "RAWAE_BIG" #n "_" #reg }

/* Keep this up-to-date when adding new registers. */
#define RKISP2_MAX_REG_LENGTH		24

static int rkisp2_debug_dump_regs(struct rkisp2_device *rkisp2,
				  struct seq_file *m, unsigned int offset,
				  const struct rkisp2_debug_register *regs)
{
	const int width = RKISP2_MAX_REG_LENGTH;
	u32 val, shd;
	int ret;

	ret = pm_runtime_get_if_in_use(rkisp2->dev);
	if (ret <= 0)
		return ret ? : -ENODATA;

	for (; regs->name; ++regs) {
		val = rkisp2_read(rkisp2, offset + regs->reg);

		if (regs->shd) {
			shd = rkisp2_read(rkisp2, offset + regs->shd);
			seq_printf(m, "%*s: 0x%08x/0x%08x\n", width, regs->name,
				   val, shd);
		} else {
			seq_printf(m, "%*s: 0x%08x\n", width, regs->name, val);
		}
	}

	pm_runtime_put(rkisp2->dev);

	return 0;
}

static int rkisp2_debug_dump_core_regs_show(struct seq_file *m, void *p)
{
	static const struct rkisp2_debug_register registers[] = {
		RKISP2_DEBUG_REG(VI_ICCL),
		RKISP2_DEBUG_REG(VI_IRCL),
		RKISP2_DEBUG_REG(VI_DPCL),
		RKISP2_DEBUG_REG(MI_CTRL),
		RKISP2_DEBUG_REG(MI_BYTE_CNT),
		RKISP2_DEBUG_REG(MI_CTRL_SHD),
		RKISP2_DEBUG_REG(MI_RIS),
		RKISP2_DEBUG_REG(MI_STATUS),
		RKISP2_DEBUG_REG(MI_DMA_CTRL),
		RKISP2_DEBUG_REG(MI_DMA_STATUS),
		{ /* Sentinel */ },
	};
	struct rkisp2_device *rkisp2 = m->private;

	return rkisp2_debug_dump_regs(rkisp2, m, 0, registers);
}
DEFINE_SHOW_ATTRIBUTE(rkisp2_debug_dump_core_regs);

static int rkisp2_debug_dump_isp_regs_show(struct seq_file *m, void *p)
{
	static const struct rkisp2_debug_register registers[] = {
		RKISP2_DEBUG_REG(ISP_CTRL),
		RKISP2_DEBUG_REG(ISP_ACQ_PROP),
		RKISP2_DEBUG_REG(ISP_FLAGS_SHD),
		RKISP2_DEBUG_REG(ISP_RIS),
		RKISP2_DEBUG_REG(ISP_ERR),
		RKISP2_DEBUG_SHD_REG(ISP_IS_H_OFFS),
		RKISP2_DEBUG_SHD_REG(ISP_IS_V_OFFS),
		RKISP2_DEBUG_SHD_REG(ISP_IS_H_SIZE),
		RKISP2_DEBUG_SHD_REG(ISP_IS_V_SIZE),
		/*
		 * Phase 0 blocks. ISP_CTRL above carries the sensor degamma
		 * enable (bit 6), the CSM full-range bits (13, 14) and CGC
		 * (bit 28 YUV limit, bit 29 ratio).
		 */
		RKISP2_DEBUG_REG3X(DEBAYER_CONTROL),
		RKISP2_DEBUG_REG3X(DEBAYER_G_INTERP),
		RKISP2_DEBUG_REG3X(DEBAYER_G_INTERP_FILTER1),
		RKISP2_DEBUG_REG3X(DEBAYER_G_INTERP_FILTER2),
		RKISP2_DEBUG_REG3X(DEBAYER_OFFSET),
		RKISP2_DEBUG_REG3X(DEBAYER_C_FILTER),
		RKISP2_DEBUG_REG3X(ISP_GAMMA_DX_LO),
		RKISP2_DEBUG_REG3X(ISP_GAMMA_DX_HI),
		RKISP2_DEBUG_REG3X(ISP_GAMMA_R_Y_0),
		RKISP2_DEBUG_REG3X(ISP_GAMMA_G_Y_0),
		RKISP2_DEBUG_REG3X(ISP_GAMMA_B_Y_0),
		RKISP2_DEBUG_REG3X(CPROC_CTRL),
		RKISP2_DEBUG_REG3X(IMG_EFF_CTRL),
		RKISP2_DEBUG_REG3X(IMG_EFF_CTRL_SHD),
		RKISP2_DEBUG_REG3X(IMG_EFF_COLOR_SEL),
		RKISP2_DEBUG_REG3X(IMG_EFF_TINT),
		RKISP2_DEBUG_REG3X(GAIN_CTRL),
		RKISP2_DEBUG_REG3X(GAIN_G0),
		RKISP2_DEBUG_REG3X(GAIN_G1_G2),
		/*
		 * Phase 1 blocks: DPCC instances 0 to 2 (MODE bit 0 is the module
		 * enable) and GIC (CONTROL bit 0). BPT_DATA reads back the last
		 * bad pixel written.
		 */
		RKISP2_DEBUG_REG3X(DPCC0_MODE),
		RKISP2_DEBUG_REG3X(DPCC0_OUTPUT_MODE),
		RKISP2_DEBUG_REG3X(DPCC0_SET_USE),
		RKISP2_DEBUG_REG3X(DPCC0_METHODS_SET_1),
		RKISP2_DEBUG_REG3X(DPCC0_METHODS_SET_2),
		RKISP2_DEBUG_REG3X(DPCC0_METHODS_SET_3),
		RKISP2_DEBUG_REG3X(DPCC0_BPT_CTRL),
		RKISP2_DEBUG_REG3X(DPCC0_BPT_NUMBER),
		RKISP2_DEBUG_REG3X(DPCC0_BPT_ADDR),
		RKISP2_DEBUG_REG3X(DPCC0_BPT_DATA),
		RKISP2_DEBUG_REG3X(DPCC0_BP_CNT),
		RKISP2_DEBUG_REG3X(DPCC0_PDAF_EN),
		RKISP2_DEBUG_REG3X(DPCC0_PDAF_POINT_EN),
		RKISP2_DEBUG_REG3X(DPCC1_MODE),
		RKISP2_DEBUG_REG3X(DPCC1_OUTPUT_MODE),
		RKISP2_DEBUG_REG3X(DPCC1_SET_USE),
		RKISP2_DEBUG_REG3X(DPCC1_METHODS_SET_1),
		RKISP2_DEBUG_REG3X(DPCC1_METHODS_SET_2),
		RKISP2_DEBUG_REG3X(DPCC1_METHODS_SET_3),
		RKISP2_DEBUG_REG3X(DPCC1_BPT_CTRL),
		RKISP2_DEBUG_REG3X(DPCC1_BPT_NUMBER),
		RKISP2_DEBUG_REG3X(DPCC1_BPT_ADDR),
		RKISP2_DEBUG_REG3X(DPCC1_BPT_DATA),
		RKISP2_DEBUG_REG3X(DPCC1_BP_CNT),
		RKISP2_DEBUG_REG3X(DPCC1_PDAF_EN),
		RKISP2_DEBUG_REG3X(DPCC1_PDAF_POINT_EN),
		RKISP2_DEBUG_REG3X(DPCC2_MODE),
		RKISP2_DEBUG_REG3X(DPCC2_OUTPUT_MODE),
		RKISP2_DEBUG_REG3X(DPCC2_SET_USE),
		RKISP2_DEBUG_REG3X(DPCC2_METHODS_SET_1),
		RKISP2_DEBUG_REG3X(DPCC2_METHODS_SET_2),
		RKISP2_DEBUG_REG3X(DPCC2_METHODS_SET_3),
		RKISP2_DEBUG_REG3X(DPCC2_BPT_CTRL),
		RKISP2_DEBUG_REG3X(DPCC2_BPT_NUMBER),
		RKISP2_DEBUG_REG3X(DPCC2_BPT_ADDR),
		RKISP2_DEBUG_REG3X(DPCC2_BPT_DATA),
		RKISP2_DEBUG_REG3X(DPCC2_BP_CNT),
		RKISP2_DEBUG_REG3X(DPCC2_PDAF_EN),
		RKISP2_DEBUG_REG3X(DPCC2_PDAF_POINT_EN),
		RKISP2_DEBUG_REG3X(GIC_CONTROL),
		RKISP2_DEBUG_REG3X(GIC_DIFF_PARA1),
		RKISP2_DEBUG_REG3X(GIC_DIFF_PARA2),
		RKISP2_DEBUG_REG3X(GIC_DIFF_PARA3),
		RKISP2_DEBUG_REG3X(GIC_DIFF_PARA4),
		RKISP2_DEBUG_REG3X(GIC_NOISE_PARA1),
		RKISP2_DEBUG_REG3X(GIC_NOISE_PARA2),
		RKISP2_DEBUG_REG3X(GIC_SIGMA_VALUE0),
		RKISP2_DEBUG_REG3X(GIC_SIGMA_VALUE7),
		/* Phase 2: BAYNR (CTRL bit 0 is the module enable) */
		RKISP2_DEBUG_REG3X(BAYNR_CTRL),
		RKISP2_DEBUG_REG3X(BAYNR_DGAIN0),
		RKISP2_DEBUG_REG3X(BAYNR_DGAIN1),
		RKISP2_DEBUG_REG3X(BAYNR_PIXDIFF),
		RKISP2_DEBUG_REG3X(BAYNR_THLD),
		RKISP2_DEBUG_REG3X(BAYNR_W1_STRENG),
		RKISP2_DEBUG_REG3X(BAYNR_SIGMAX01),
		RKISP2_DEBUG_REG3X(BAYNR_SIGMAY01),
		RKISP2_DEBUG_REG3X(BAYNR_SIGMAY1415),
		RKISP2_DEBUG_REG3X(BAYNR_WRIT_D),
		RKISP2_DEBUG_REG3X(BAYNR_LG_OFF),
		RKISP2_DEBUG_REG3X(BAYNR_DAT_MAX),
		/* YNR (GLOBAL_CTRL bit 0 is the module enable) */
		RKISP2_DEBUG_REG3X(YNR_GLOBAL_CTRL),
		RKISP2_DEBUG_REG3X(YNR_RNR_MAX_R),
		RKISP2_DEBUG_REG3X(YNR_RNR_CENTER_COOR),
		RKISP2_DEBUG_REG3X(YNR_LOWNR_CTRL3),
		RKISP2_DEBUG_REG3X(YNR_GAUSS1_COEFF),
		RKISP2_DEBUG_REG3X(YNR_DIRECTION_W_0_3),
		RKISP2_DEBUG_REG3X(YNR_SGM_DX_0_1),
		RKISP2_DEBUG_REG3X(YNR_LSGM_Y_16),
		RKISP2_DEBUG_REG3X(YNR_HSGM_Y_16),
		RKISP2_DEBUG_REG3X(YNR_RNR_STRENGTH16),
		/* CNR (CTRL bit 0 enable; EXGAIN bit 15 means global gain) */
		RKISP2_DEBUG_REG3X(CNR_CTRL),
		RKISP2_DEBUG_REG3X(CNR_EXGAIN),
		RKISP2_DEBUG_REG3X(CNR_GAIN_PARA),
		RKISP2_DEBUG_REG3X(CNR_LBF5_WEITD0_3),
		RKISP2_DEBUG_REG3X(CNR_HBF5),
		RKISP2_DEBUG_REG3X(CNR_LBF3),
		RKISP2_DEBUG_REG3X(CNR_SIGMA0),
		RKISP2_DEBUG_REG3X(CNR_SIGMA3),
		/* SHARP (EN bit 0 is the module enable, RATIO byte 3 is sharp_ratio) */
		RKISP2_DEBUG_REG3X(SHARP_EN),
		RKISP2_DEBUG_REG3X(SHARP_RATIO),
		RKISP2_DEBUG_REG3X(SHARP_LUMA_DX),
		RKISP2_DEBUG_REG3X(SHARP_PBF_SIGMA_INV_0),
		RKISP2_DEBUG_REG3X(SHARP_BF_SIGMA_INV_0),
		RKISP2_DEBUG_REG3X(SHARP_SIGMA_SHIFT),
		RKISP2_DEBUG_REG3X(SHARP_EHF_TH_0),
		RKISP2_DEBUG_REG3X(SHARP_CLIP_HF_0),
		RKISP2_DEBUG_REG3X(SHARP_GAUS_COEF0),
		/* DRC (CTRL0 bit 0 is the module enable) */
		RKISP2_DEBUG_REG3X(DRC_CTRL0),
		RKISP2_DEBUG_REG3X(DRC_CTRL1),
		RKISP2_DEBUG_REG3X(DRC_LPRATIO),
		RKISP2_DEBUG_REG3X(DRC_EXPLRATIO),
		RKISP2_DEBUG_REG3X(DRC_SIGMA),
		RKISP2_DEBUG_REG3X(DRC_BILAT),
		RKISP2_DEBUG_REG3X(DRC_GAIN_Y0),
		RKISP2_DEBUG_REG3X(DRC_COMPRES_Y8),
		RKISP2_DEBUG_REG3X(DRC_SCALE_Y8),
		RKISP2_DEBUG_REG3X(DRC_IIRWG_GAIN),
		/* DHAZ (CTRL bit 0 enable, bit 25 soft write-back) */
		RKISP2_DEBUG_REG3X(DHAZ_CTRL),
		RKISP2_DEBUG_REG3X(DHAZ_CTRL_SHD),
		RKISP2_DEBUG_REG3X(DHAZ_ADP0),
		RKISP2_DEBUG_REG3X(DHAZ_ADP_HIST0),
		RKISP2_DEBUG_REG3X(DHAZ_IIR0),
		RKISP2_DEBUG_REG3X(DHAZ_SOFT_CFG0),
		RKISP2_DEBUG_REG3X(DHAZ_ENH_CURVE0),
		RKISP2_DEBUG_REG3X(DHAZ_GAIN_IDX3),
		RKISP2_DEBUG_REG3X(DHAZ_GAIN_LUT8),
		RKISP2_DEBUG_REG3X(DHAZ_ADT_WR0),
		RKISP2_DEBUG_REG3X(DHAZ_HIST_WR0),
		RKISP2_DEBUG_REG3X(DHAZ_ADT_WR1),
		RKISP2_DEBUG_REG3X(DHAZ_HIST_WR20),
		RKISP2_DEBUG_REG3X(DHAZ_HIST_WR21),
		/* DHAZ read values (RKISP2_STATS_BLOCK_DHAZ) */
		RKISP2_DEBUG_REG3X(DHAZ_SUMH_RD),
		RKISP2_DEBUG_REG3X(DHAZ_ADP_RD0),
		RKISP2_DEBUG_REG3X(DHAZ_ADP_RD1),
		RKISP2_DEBUG_REG3X(DHAZ_HIST_REG0),
		RKISP2_DEBUG_REG3X(DHAZ_HIST_REG31),
		/* 3D LUT (CTRL bit 0 enable, UPDATE bit 0, table by DMA) */
		/*
		 * HDRMGE (CTRL bit 0 enable, bit 1 short base, bits 3:2 mode).
		 * The coefficients are programmed while the module is disabled
		 * on a single exposure, so they read back either way.
		 */
		RKISP2_DEBUG_REG3X(HDRMGE_CTRL),
		RKISP2_DEBUG_REG3X(HDRMGE_GAIN0),
		RKISP2_DEBUG_REG3X(HDRMGE_GAIN1),
		RKISP2_DEBUG_REG3X(HDRMGE_GAIN2),
		RKISP2_DEBUG_REG3X(HDRMGE_LIGHTZ),
		RKISP2_DEBUG_REG3X(HDRMGE_MS_DIFF),
		RKISP2_DEBUG_REG3X(HDRMGE_LM_DIFF),
		RKISP2_DEBUG_REG3X(HDRMGE_DIFF_Y0),
		RKISP2_DEBUG_REG3X(HDRMGE_DIFF_Y16),
		RKISP2_DEBUG_REG3X(HDRMGE_OVER_Y0),
		RKISP2_DEBUG_REG3X(HDRMGE_OVER_Y16),
		/*
		 * Readback input: CTRL0 bits 11:8 input mode (4 one exposure,
		 * 5 two), RAW_RD_CTRL channel select, the long (RAW0) and
		 * short (RAW2) read bases.
		 */
		{ CSI2RX_CTRL0, 0, "CSI2RX_CTRL0" },
		{ CSI2RX_RAW_RD_CTRL, 0, "CSI2RX_RAW_RD_CTRL" },
		{ MI_RAW0_RD_BASE, 0, "MI_RAW0_RD_BASE" },
		{ MI_RAW2_RD_BASE, 0, "MI_RAW2_RD_BASE" },
		/* BAY3D (CTRL bit 0 enable) and its in-place 3DNR buffers */
		RKISP2_DEBUG_REG3X(BAY3D_CTRL),
		RKISP2_DEBUG_REG3X(BAY3D_KALRATIO),
		RKISP2_DEBUG_REG3X(BAY3D_GLBPK2),
		RKISP2_DEBUG_REG3X(BAY3D_WGTLMT),
		RKISP2_DEBUG_REG3X(BAY3D_SIG0_X0),
		RKISP2_DEBUG_REG3X(BAY3D_SIG2_Y7),
		RKISP2_DEBUG_REG3X(BAY3D_MI_ST),
		RKISP2_DEBUG_REG3X(BAY3D_RO_CNT),
		RKISP2_DEBUG_REG3X(ISP_CTRL1),
		RKISP2_DEBUG_REG3X(MI_WR_CTRL2),
		RKISP2_DEBUG_REG3X(MI_BAY3D_IIR_WR_BASE),
		RKISP2_DEBUG_REG3X(MI_BAY3D_IIR_WR_SIZE),
		RKISP2_DEBUG_REG3X(MI_BAY3D_IIR_WR_BASE_SHD),
		RKISP2_DEBUG_REG3X(MI_BAY3D_IIR_RD_BASE),
		RKISP2_DEBUG_REG3X(MI_BAY3D_IIR_RD_BASE_SHD),
		RKISP2_DEBUG_REG3X(MI_BAY3D_CUR_WR_BASE),
		RKISP2_DEBUG_REG3X(MI_BAY3D_CUR_WR_SIZE),
		RKISP2_DEBUG_REG3X(MI_BAY3D_CUR_RD_BASE),
		RKISP2_DEBUG_REG3X(MI_BAY3D_DS_WR_BASE),
		RKISP2_DEBUG_REG3X(MI_BAY3D_DS_WR_SIZE),
		RKISP2_DEBUG_REG3X(MI_BAY3D_DS_RD_BASE),
		/* CAC (CTRL bit 0 enable, bit 4 LUT enable) and its mesh DMA */
		RKISP2_DEBUG_REG3X(CAC_CTRL),
		RKISP2_DEBUG_REG3X(CAC_PSF_PARA),
		RKISP2_DEBUG_REG3X(CAC_STRENGTH_CENTER),
		RKISP2_DEBUG_REG3X(CAC_STRENGTH0),
		RKISP2_DEBUG_REG3X(CAC_STRENGTH10),
		RKISP2_DEBUG_REG3X(MI_LUT_CAC_RD_BASE),
		RKISP2_DEBUG_REG3X(MI_LUT_CAC_RD_H_WSIZE),
		RKISP2_DEBUG_REG3X(MI_LUT_CAC_RD_V_SIZE),
		/* LDCH (STS bit 0 enable) and its mesh DMA */
		RKISP2_DEBUG_REG3X(LDCH_STS),
		RKISP2_DEBUG_REG3X(MI_LUT_LDCH_RD_BASE),
		RKISP2_DEBUG_REG3X(MI_LUT_LDCH_RD_H_WSIZE),
		RKISP2_DEBUG_REG3X(MI_LUT_LDCH_RD_V_SIZE),
		RKISP2_DEBUG_REG3X(3DLUT_CTRL),
		RKISP2_DEBUG_REG3X(3DLUT_UPDATE),
		RKISP2_DEBUG_REG3X(MI_LUT_3D_RD_BASE),
		RKISP2_DEBUG_REG3X(MI_LUT_3D_RD_WSIZE),
		/*
		 * Phase 3 measurement engines. CTRL bit 0 is each engine's
		 * enable and bit 31 its measure-done flag. VI_ISP_PATH holds the
		 * tap selects, ISP_3A_IMSC the 3A interrupt mask and
		 * ISP_3A_RIS the raw 3A status, which also shows an engine's
		 * measurement that finished after its interrupt was masked.
		 * Left core.
		 */
		RKISP2_DEBUG_REG3X(VI_ISP_PATH),
		RKISP2_DEBUG_REG3X(ISP_3A_IMSC),
		RKISP2_DEBUG_REG3X(ISP_3A_RIS),
		RKISP2_DEBUG_REG3X(RAWAWB_CTRL),
		RKISP2_DEBUG_REG3X(RAWAWB_BLK_CTRL),
		RKISP2_DEBUG_REG3X(RAWAWB_WIN_OFFS),
		RKISP2_DEBUG_REG3X(RAWAWB_WIN_SIZE),
		RKISP2_DEBUG_REG3X(RAWAWB_LIMIT_RG_MAX),
		RKISP2_DEBUG_REG3X(RAWAWB_LIMIT_BY_MIN),
		RKISP2_DEBUG_REG3X(RAWAWB_WEIGHT_CURVE_CTRL),
		RKISP2_DEBUG_REG3X(RAWAWB_YWEIGHT_CURVE_YCOOR8),
		RKISP2_DEBUG_REG3X(RAWAWB_PRE_WBGAIN_INV),
		RKISP2_DEBUG_REG3X(RAWAWB_UV_DETC_VERTEX0_0),
		RKISP2_DEBUG_REG3X(RAWAWB_UV_DETC_ISLOPE30_6),
		RKISP2_DEBUG_REG3X(RAWAWB_YUV_RGB2ROTY_0),
		RKISP2_DEBUG_REG3X(RAWAWB_YUV_X1X2_DIS_0),
		RKISP2_DEBUG_REG3X(RAWAWB_RGB2XY_MAT0_XY),
		RKISP2_DEBUG_REG3X(RAWAWB_XY_DETC_NOR_X_0),
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW_EXC_CTRL),
		/* Multiwindow SIZE holds the end coordinate (offset + size). */
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW0_OFFS),
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW0_SIZE),
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW1_OFFS),
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW1_SIZE),
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW2_OFFS),
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW2_SIZE),
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW3_OFFS),
		RKISP2_DEBUG_REG3X(RAWAWB_MULTIWINDOW3_SIZE),
		RKISP2_DEBUG_REG3X(RAWAWB_EXC_WP_REGION0_XU),
		RKISP2_DEBUG_REG3X(RAWAWB_WP_NUM_NOR_0),
		/* Big AE windows: rawae1 is BIG2 */
		RKISP2_DEBUG_AEBIG(2, CTRL),
		RKISP2_DEBUG_AEBIG(2, BLK_SIZE),
		RKISP2_DEBUG_AEBIG(2, OFFSET),
		RKISP2_DEBUG_AEBIG(2, WND1_SIZE),
		RKISP2_DEBUG_AEBIG(2, WND1_OFFSET),
		RKISP2_DEBUG_AEBIG(2, WND4_SIZE),
		RKISP2_DEBUG_AEBIG(2, WND1_SUMG),
		/* rawae2 is BIG3 */
		RKISP2_DEBUG_AEBIG(3, CTRL),
		RKISP2_DEBUG_AEBIG(3, BLK_SIZE),
		RKISP2_DEBUG_AEBIG(3, OFFSET),
		RKISP2_DEBUG_AEBIG(3, WND1_SIZE),
		RKISP2_DEBUG_AEBIG(3, WND1_OFFSET),
		RKISP2_DEBUG_AEBIG(3, WND4_SIZE),
		RKISP2_DEBUG_AEBIG(3, WND1_SUMG),
		/* rawae3 is BIG1 */
		RKISP2_DEBUG_AEBIG(1, CTRL),
		RKISP2_DEBUG_AEBIG(1, BLK_SIZE),
		RKISP2_DEBUG_AEBIG(1, OFFSET),
		RKISP2_DEBUG_AEBIG(1, WND1_SIZE),
		RKISP2_DEBUG_AEBIG(1, WND1_OFFSET),
		RKISP2_DEBUG_AEBIG(1, WND4_SIZE),
		RKISP2_DEBUG_AEBIG(1, WND1_SUMG),
		/* AF (CTRL bit 12 is the AF-AE mode that takes over BIG1) */
		RKISP2_DEBUG_REG3X(RAWAF_CTRL),
		RKISP2_DEBUG_REG3X(RAWAF_OFFSET_WINA),
		RKISP2_DEBUG_REG3X(RAWAF_SIZE_WINA),
		RKISP2_DEBUG_REG3X(RAWAF_OFFSET_WINB),
		RKISP2_DEBUG_REG3X(RAWAF_SIZE_WINB),
		RKISP2_DEBUG_REG3X(RAWAF_INT_LINE),
		RKISP2_DEBUG_REG3X(RAWAF_THRES),
		RKISP2_DEBUG_REG3X(RAWAF_VAR_SHIFT),
		RKISP2_DEBUG_REG3X(RAWAF_HVIIR_VAR_SHIFT),
		RKISP2_DEBUG_REG3X(RAWAF_GAMMA_Y0),
		RKISP2_DEBUG_REG3X(RAWAF_GAMMA_Y8),
		RKISP2_DEBUG_REG3X(RAWAF_HIIR_THRESH),
		RKISP2_DEBUG_REG3X(RAWAF_H1_IIR1_COE01),
		RKISP2_DEBUG_REG3X(RAWAF_H2_IIR2_COE45),
		RKISP2_DEBUG_REG3X(RAWAF_V_IIR_COE0),
		RKISP2_DEBUG_REG3X(RAWAF_V_IIR_COE8),
		RKISP2_DEBUG_REG3X(RAWAF_V_FIR_COE0),
		RKISP2_DEBUG_REG3X(RAWAF_H_CURVEL),
		RKISP2_DEBUG_REG3X(RAWAF_V_CURVEH),
		RKISP2_DEBUG_REG3X(RAWAF_HIGHLIT_THRESH),
		RKISP2_DEBUG_REG3X(RAWAF_SUM_B),
		RKISP2_DEBUG_REG3X(RAWAF_INT_STATE),
		{ /* Sentinel */ },
	};
	struct rkisp2_device *rkisp2 = m->private;

	return rkisp2_debug_dump_regs(rkisp2, m, 0, registers);
}
DEFINE_SHOW_ATTRIBUTE(rkisp2_debug_dump_isp_regs);

static int rkisp2_debug_dump_mi_mp_show(struct seq_file *m, void *p)
{
	static const struct rkisp2_debug_register registers[] = {
		RKISP2_DEBUG_REG(MI_MP_Y_BASE_AD_INIT),
		RKISP2_DEBUG_REG(MI_MP_Y_BASE_AD_INIT2),
		RKISP2_DEBUG_REG(MI_MP_Y_BASE_AD_SHD),
		RKISP2_DEBUG_REG(MI_MP_Y_SIZE_INIT),
		RKISP2_DEBUG_REG(MI_MP_Y_SIZE_INIT),
		RKISP2_DEBUG_REG(MI_MP_Y_SIZE_SHD),
		RKISP2_DEBUG_REG(MI_MP_Y_OFFS_CNT_SHD),
		{ /* Sentinel */ },
	};
	struct rkisp2_device *rkisp2 = m->private;

	return rkisp2_debug_dump_regs(rkisp2, m, 0, registers);
}
DEFINE_SHOW_ATTRIBUTE(rkisp2_debug_dump_mi_mp);

/*
 * LDCH experiments (ldch_mode): everything a stall dump needs in one file,
 * read while the stream runs. The ISP state (CTRL/CTRL1, raw interrupts,
 * error, input flags), the MI state (status, raw interrupts, read/write
 * control), gain (exclusive with LDCH), LDCH_STS (bit 0 enable, bits 25:24
 * LUT mode, bit 29 map error, bit 31 force update) and its mesh DMA
 * registers, CAC's mesh DMA for comparison, then the driver's view: the
 * mode of this stream and the LDCH_STS samples of the last frame ends.
 */
static int rkisp2_debug_dump_ldch_show(struct seq_file *m, void *p)
{
	static const struct rkisp2_debug_register registers[] = {
		RKISP2_DEBUG_REG(VI_ICCL),
		RKISP2_DEBUG_REG(ISP_CTRL),
		RKISP2_DEBUG_REG3X(ISP_CTRL1),
		RKISP2_DEBUG_REG(ISP_RIS),
		RKISP2_DEBUG_REG(ISP_ERR),
		RKISP2_DEBUG_REG(ISP_FLAGS_SHD),
		RKISP2_DEBUG_REG(MI_CTRL),
		RKISP2_DEBUG_REG(MI_STATUS),
		RKISP2_DEBUG_REG(MI_RIS),
		RKISP2_DEBUG_REG3X(MI_WR_CTRL2),
		RKISP2_DEBUG_REG3X(MI_RD_CTRL2),
		RKISP2_DEBUG_REG3X(GAIN_CTRL),
		RKISP2_DEBUG_REG3X(LDCH_STS),
		RKISP2_DEBUG_REG3X(MI_LUT_LDCH_RD_BASE),
		RKISP2_DEBUG_REG3X(MI_LUT_LDCH_RD_H_WSIZE),
		RKISP2_DEBUG_REG3X(MI_LUT_LDCH_RD_V_SIZE),
		RKISP2_DEBUG_REG3X(CAC_CTRL),
		RKISP2_DEBUG_REG3X(MI_LUT_CAC_RD_BASE),
		{ /* Sentinel */ },
	};
	struct rkisp2_device *rkisp2 = m->private;
	const struct rkisp2_ldch_exp *x = &rkisp2->params.ldch_exp;
	const struct rkisp2_cac_trace *ct = &rkisp2->params.cac_trace;
	const struct rkisp2_lut_prime *pr = &rkisp2->params.prime;
	u32 i, n, first;
	int ret;

	ret = rkisp2_debug_dump_regs(rkisp2, m, 0, registers);
	if (ret)
		return ret;

	seq_printf(m, "%*s: %u flags 0x%x on %d arm %d small %d\n",
		   RKISP2_MAX_REG_LENGTH, "ldch_mode", READ_ONCE(x->mode),
		   READ_ONCE(x->flags), READ_ONCE(rkisp2->params.ldch_on),
		   READ_ONCE(x->arm), READ_ONCE(x->small));
	seq_printf(m, "%*s: forced %u latched %u map_err %u first %u clr %u\n",
		   RKISP2_MAX_REG_LENGTH, "ldch_updates", READ_ONCE(x->forced),
		   READ_ONCE(x->latched), READ_ONCE(x->map_err),
		   READ_ONCE(x->map_err_frame), READ_ONCE(x->map_clr));
	seq_printf(m, "%*s: %u complete %lu\n", RKISP2_MAX_REG_LENGTH,
		   "frame_sequence", READ_ONCE(rkisp2->isp.frame_sequence),
		   READ_ONCE(rkisp2->debug.complete_frames));

	n = READ_ONCE(x->trace_n);
	first = n > RKISP2_LDCH_TRACE_LEN ? n - RKISP2_LDCH_TRACE_LEN : 0;
	for (i = first; i < n; i++)
		seq_printf(m, "%*s: frame %u LDCH_STS 0x%08x\n",
			   RKISP2_MAX_REG_LENGTH, "ldch_trace",
			   x->trace[i % RKISP2_LDCH_TRACE_LEN].frame,
			   x->trace[i % RKISP2_LDCH_TRACE_LEN].sts);

	/* Mesh pre-read priming (struct rkisp2_lut_prime), this or the last stream */
	seq_printf(m, "%*s: n %u fetched %u extra %u frame %u us %u CAC_CTRL 0x%08x LDCH_STS 0x%08x\n",
		   RKISP2_MAX_REG_LENGTH, "lut_prime", READ_ONCE(pr->n),
		   READ_ONCE(pr->fetched), READ_ONCE(pr->extra),
		   READ_ONCE(pr->frame), READ_ONCE(pr->us),
		   READ_ONCE(pr->cac), READ_ONCE(pr->ldch));

	/* CAC stall trace (struct rkisp2_cac_trace), this or the last stream */
	seq_printf(m, "%*s: events %u cfg_upd %u live %d\n",
		   RKISP2_MAX_REG_LENGTH, "cac_trace",
		   READ_ONCE(ct->n), READ_ONCE(ct->cfg_upd),
		   READ_ONCE(rkisp2->params.cac.live));
	for (i = 0; i < RKISP2_CAC_TRACE_LEN; i++) {
		if (!ct->ev[i].what)
			continue;
		seq_printf(m, "%*s: %2u frame %u what 0x%03x %08x %08x %08x %08x\n",
			   RKISP2_MAX_REG_LENGTH, "cac_ev", i, ct->ev[i].frame,
			   ct->ev[i].what, ct->ev[i].a, ct->ev[i].b,
			   ct->ev[i].c, ct->ev[i].d);
	}

	return 0;
}
DEFINE_SHOW_ATTRIBUTE(rkisp2_debug_dump_ldch);

#define RKISP2_DEBUG_DATA_COUNT_BINS	32
#define RKISP2_DEBUG_DATA_COUNT_STEP	(4096 / RKISP2_DEBUG_DATA_COUNT_BINS)

static int rkisp2_debug_input_status_show(struct seq_file *m, void *p)
{
	struct rkisp2_device *rkisp2 = m->private;
	u16 data_count[RKISP2_DEBUG_DATA_COUNT_BINS] = { };
	unsigned int hsync_count = 0;
	unsigned int vsync_count = 0;
	unsigned int i;
	u32 data;
	u32 val;
	int ret;

	ret = pm_runtime_get_if_in_use(rkisp2->dev);
	if (ret <= 0)
		return ret ? : -ENODATA;

	/* Sample the ISP input port status 10000 times with a 1µs interval. */
	for (i = 0; i < 10000; ++i) {
		val = rkisp2_read(rkisp2, RKISP2_CIF_ISP_FLAGS_SHD);

		data = (val & RKISP2_CIF_ISP_FLAGS_SHD_S_DATA_MASK)
		     >> RKISP2_CIF_ISP_FLAGS_SHD_S_DATA_SHIFT;
		data_count[data / RKISP2_DEBUG_DATA_COUNT_STEP]++;

		if (val & RKISP2_CIF_ISP_FLAGS_SHD_S_HSYNC)
			hsync_count++;
		if (val & RKISP2_CIF_ISP_FLAGS_SHD_S_VSYNC)
			vsync_count++;

		udelay(1);
	}

	pm_runtime_put(rkisp2->dev);

	seq_printf(m, "vsync: %u, hsync: %u\n", vsync_count, hsync_count);
	seq_puts(m, "data:\n");
	for (i = 0; i < ARRAY_SIZE(data_count); ++i)
		seq_printf(m, "- [%04u:%04u]: %u\n",
			   i * RKISP2_DEBUG_DATA_COUNT_STEP,
			   (i + 1) * RKISP2_DEBUG_DATA_COUNT_STEP - 1,
			   data_count[i]);

	return 0;
}
DEFINE_SHOW_ATTRIBUTE(rkisp2_debug_input_status);

void rkisp2_debug_init(struct rkisp2_device *rkisp2)
{
	struct rkisp2_debug *debug = &rkisp2->debug;
	struct dentry *regs_dir;

	debug->debugfs_dir = debugfs_create_dir(dev_name(rkisp2->dev), NULL);

	debugfs_create_ulong("data_loss", 0444, debug->debugfs_dir,
			     &debug->data_loss);
	debugfs_create_ulong("outform_size_err", 0444,  debug->debugfs_dir,
			     &debug->outform_size_error);
	debugfs_create_ulong("img_stabilization_size_error", 0444,
			     debug->debugfs_dir,
			     &debug->img_stabilization_size_error);
	debugfs_create_ulong("inform_size_error", 0444,  debug->debugfs_dir,
			     &debug->inform_size_error);
	debugfs_create_ulong("irq_delay", 0444,  debug->debugfs_dir,
			     &debug->irq_delay);
	debugfs_create_ulong("mipi_error", 0444, debug->debugfs_dir,
			     &debug->mipi_error);
	debugfs_create_ulong("stats_error", 0444, debug->debugfs_dir,
			     &debug->stats_error);
	debugfs_create_ulong("stats3a_irq", 0444, debug->debugfs_dir,
			     &debug->stats3a_irq);
	debugfs_create_ulong("mp_stop_timeout", 0444, debug->debugfs_dir,
			     &debug->stop_timeout[RKISP2_MAINPATH]);
	debugfs_create_ulong("sp_stop_timeout", 0444, debug->debugfs_dir,
			     &debug->stop_timeout[RKISP2_SELFPATH]);
	debugfs_create_ulong("mp_frame_drop", 0444, debug->debugfs_dir,
			     &debug->frame_drop[RKISP2_MAINPATH]);
	debugfs_create_ulong("sp_frame_drop", 0444, debug->debugfs_dir,
			     &debug->frame_drop[RKISP2_SELFPATH]);
	debugfs_create_ulong("complete_frames", 0444, debug->debugfs_dir,
			     &debug->complete_frames);
	debugfs_create_ulong("rawrd_frameloss", 0444, debug->debugfs_dir,
			     &debug->rawrd_frameloss);
	debugfs_create_ulong("rawrd_kick_isr", 0444, debug->debugfs_dir,
			     &debug->rawrd_kick_isr);
	debugfs_create_ulong("rawrd_kick_idle", 0444, debug->debugfs_dir,
			     &debug->rawrd_kick_idle);
	debugfs_create_ulong("rawrd_watchdog", 0444, debug->debugfs_dir,
			     &debug->rawrd_watchdog);
	debugfs_create_ulong("rawrd_stop_timeout", 0444, debug->debugfs_dir,
			     &debug->rawrd_stop_timeout);
	debugfs_create_ulong("params_latched", 0444, debug->debugfs_dir,
			     &rkisp2->params.rdbk_latched);
	/* Whether the running readback takes two exposures per frame. */
	debugfs_create_bool("rawrd_hdr_x2", 0444, debug->debugfs_dir,
			    &rkisp2->dmarx.hdr_x2);
	debugfs_create_ulong("stats3a_hist_ch0_count", 0444, debug->debugfs_dir,
			     &debug->stats3a_hist_ch0_count);
	debugfs_create_ulong("stats3a_hist_ch1_count", 0444, debug->debugfs_dir,
			     &debug->stats3a_hist_ch1_count);
	debugfs_create_ulong("stats3a_hist_ch2_count", 0444, debug->debugfs_dir,
			     &debug->stats3a_hist_ch2_count);
	debugfs_create_ulong("stats3a_hist_big_count", 0444, debug->debugfs_dir,
			     &debug->stats3a_hist_big_count);
	debugfs_create_ulong("stats3a_awb_count", 0444, debug->debugfs_dir,
			     &debug->stats3a_awb_count);
	debugfs_create_ulong("stats3a_awb_done_count", 0444, debug->debugfs_dir,
			     &debug->stats3a_awb_done_count);
	debugfs_create_file("input_status", 0444, debug->debugfs_dir, rkisp2,
			    &rkisp2_debug_input_status_fops);

	regs_dir = debugfs_create_dir("regs", debug->debugfs_dir);

	debugfs_create_file("core", 0444, regs_dir, rkisp2,
			    &rkisp2_debug_dump_core_regs_fops);
	debugfs_create_file("isp", 0444, regs_dir, rkisp2,
			    &rkisp2_debug_dump_isp_regs_fops);
	debugfs_create_file("mi_mp", 0444, regs_dir, rkisp2,
			    &rkisp2_debug_dump_mi_mp_fops);
	debugfs_create_file("ldch", 0444, regs_dir, rkisp2,
			    &rkisp2_debug_dump_ldch_fops);
}

void rkisp2_debug_cleanup(struct rkisp2_device *rkisp2)
{
	debugfs_remove_recursive(rkisp2->debug.debugfs_dir);
}
