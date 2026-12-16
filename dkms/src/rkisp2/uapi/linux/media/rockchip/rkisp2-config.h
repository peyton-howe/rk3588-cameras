/* SPDX-License-Identifier: ((GPL-2.0-or-later WITH Linux-syscall-note) OR MIT) */
/*
 * Rockchip ISP2 userspace API
 * Copyright (C) 2017 Rockchip Electronics Co., Ltd.
 * Copyright (C) 2026 Ideas on Board Oy.
 */

#ifndef _UAPI_RKISP2_CONFIG_H
#define _UAPI_RKISP2_CONFIG_H

#ifdef __KERNEL__
#include <linux/build_bug.h>
#endif /* __KERNEL__ */
#include <linux/types.h>

#include <linux/media/v4l2-isp.h>

/* 7.2 only has the params_* name; 7.3+ has the generic one and a compat macro. */
#ifndef v4l2_isp_params_block_header
#define v4l2_isp_block_header v4l2_isp_params_block_header
#endif

#define RKISP2_ISP_GAMMA_OUT_MAX_SEGMENTS   49

#define RKISP2_ISP_LSC_SAMPLES_MAX		17
#define RKISP2_ISP_LSC_SECTORS_TBL_SIZE_MAX	16

#define RKISP2_ISP_AE_MEAN_MAX_LITE	25
#define RKISP2_ISP_AE_MEAN_MAX_BIG	225

#define RKISP2_ISP_HIST_WEIGHT_GRIDS_SIZE_LITE	25
#define RKISP2_ISP_HIST_WEIGHT_GRIDS_SIZE_BIG	225
#define RKISP2_ISP_HIST_WEIGHT_GRIDS_SIZE_MAX		RKISP2_ISP_HIST_WEIGHT_GRIDS_SIZE_BIG

#define RKISP2_ISP_HIST_BIN_N_MAX	256

#define RKISP2_ISP_AWB_COUNTS_SIZE	225

/* Dehaze histogram IIR: 64 samples read (HIST_REG0..31), 64 written (HIST_WR0..21) */
#define RKISP2_DHAZ_HIST_IIR_NUM	64
#define RKISP2_DHAZ_HIST_WR_NUM		64

/**
 * enum rkisp2_isp_version - ISP variants
 *
 * @RKISP3_V0: Used at least in RK3588
 */
enum rkisp2_isp_version {
	RKISP3_V0 = 30,
};

/* See enum rkisp2_isp_goc_segments for logarithmic segment sizes */
enum rkisp2_isp_goc_mode {
	RKISP2_ISP_GOC_MODE_LOGARITHMIC,
	RKISP2_ISP_GOC_MODE_EQUIDISTANT
};

/*
 * The segments are:
 * 1 x8, 2 x4, 4 x4, 8 x4, 16 x4, 32 x4, 64 x4, 128 x4, 256 x4, 512 x4
 * In 48-segment mode, the last group of 512 x4 becomes 256 x8
 */
enum rkisp2_isp_goc_segments {
	RKISP2_ISP_GOC_SEGMENTS_44,
	RKISP2_ISP_GOC_SEGMENTS_48
};

enum rkisp2_isp_lsc_config {
	RKISP2_ISP_LSC_CONFIG_8X8,
	RKISP2_ISP_LSC_CONFIG_16X16
};

enum rkisp2_isp_set_active_table_when {
	RKISP2_ISP_LSC_SET_ACTIVE_TABLE_AFTER,
	RKISP2_ISP_LSC_SET_ACTIVE_TABLE_BEFORE,
};

enum rkisp2_isp_crop_en {
	RKISP2_ISP_CROP_ENABLE_MAIN = 0x1,
	RKISP2_ISP_CROP_ENABLE_SELF = 0x2,
};

enum rkisp2_isp_histogram_mode {
	RKISP2_ISP_HISTOGRAM_MODE_DISABLE,
	RKISP2_ISP_HISTOGRAM_MODE_R_HISTOGRAM = 2,
	RKISP2_ISP_HISTOGRAM_MODE_G_HISTOGRAM,
	RKISP2_ISP_HISTOGRAM_MODE_B_HISTOGRAM,
	RKISP2_ISP_HISTOGRAM_MODE_Y_HISTOGRAM
};

/*
 * This selects which bits are used from the input data to compute the
 * histogram
 */
enum rkisp2_isp_histogram_data_sel {
	RKISP2_ISP_HISTOGRAM_DATA_SEL_11_4,
	RKISP2_ISP_HISTOGRAM_DATA_SEL_10_3,
	RKISP2_ISP_HISTOGRAM_DATA_SEL_9_2,
	RKISP2_ISP_HISTOGRAM_DATA_SEL_8_1,
	RKISP2_ISP_HISTOGRAM_DATA_SEL_7_0,
};

/*---------- Statistics ------------*/

/**
 * enum rkisp2_stats_block_type - RkISP2 extensible stats block types
 *
 * @RKISP2_STATS_BLOCK_AE_LITE: Auto exposite (lite) measurements
 * @RKISP2_STATS_BLOCK_HIST_LITE: Histogram (lite)
 * @RKISP2_STATS_BLOCK_HIST_BIG0: Histogram (big 0)
 * @RKISP2_STATS_BLOCK_HIST_BIG1: Histogram (big 1)
 * @RKISP2_STATS_BLOCK_HIST_BIG2: Histogram (big 2)
 * @RKISP2_STATS_BLOCK_AWB: Auto white balance counts
 * @RKISP2_STATS_BLOCK_BLS: Black level measured values
 * @RKISP2_STATS_BLOCK_RAWAWB: Full ISP30 AWB white-point sums
 * @RKISP2_STATS_BLOCK_RAWAE1: Big AE window 1 (RAWAE_BIG2 registers)
 * @RKISP2_STATS_BLOCK_RAWAE2: Big AE window 2 (RAWAE_BIG3 registers)
 * @RKISP2_STATS_BLOCK_RAWAE3: Big AE window 3 (RAWAE_BIG1 registers)
 * @RKISP2_STATS_BLOCK_RAWAF: Auto focus measure (RAWAF)
 * @RKISP2_STATS_BLOCK_DHAZ: Dehaze histogram IIR and adaptive values
 */
enum rkisp2_stats_block_type {
	RKISP2_STATS_BLOCK_AE_LITE,
	RKISP2_STATS_BLOCK_HIST_LITE,
	RKISP2_STATS_BLOCK_HIST_BIG0,
	RKISP2_STATS_BLOCK_HIST_BIG1,
	RKISP2_STATS_BLOCK_HIST_BIG2,
	RKISP2_STATS_BLOCK_AWB,
	RKISP2_STATS_BLOCK_BLS,
	RKISP2_STATS_BLOCK_RAWAWB,
	RKISP2_STATS_BLOCK_RAWAE1,
	RKISP2_STATS_BLOCK_RAWAE2,
	RKISP2_STATS_BLOCK_RAWAE3,
	RKISP2_STATS_BLOCK_RAWAF,
	RKISP2_STATS_BLOCK_DHAZ,
};

/**
 * struct rkisp2_stats_ae_lite - statistics auto exposure data
 *
 * @header: block header (type = RKISP2_STATS_BLOCK_AE_LITE)
 * @exp_mean_r: Mean luminance value of block xy for r channel
 * @exp_mean_g: Mean luminance value of block xy for g channel
 * @exp_mean_b: Mean luminance value of block xy for b channel
 * @done: This set to nonzero when the stats are ready
 * @reserved: padding
 *
 * Image is divided into 5x5 blocks on lite and 15x15 blocks on big.
 */
struct rkisp2_stats_ae_lite {
	struct v4l2_isp_block_header header;
	__u16 exp_mean_r[RKISP2_ISP_AE_MEAN_MAX_LITE];
	__u16 exp_mean_g[RKISP2_ISP_AE_MEAN_MAX_LITE];
	__u16 exp_mean_b[RKISP2_ISP_AE_MEAN_MAX_LITE];
	__u8 done;
	__u8 reserved;
};

/**
 * struct rkisp2_stats_hist - statistics histogram data
 *
 * @header: block header (type = RKISP2_STATS_BLOCK_HIST_{LITE,BIG0,BIG1,BIG2})
 * @hist_bins: measured bin counters. Each bin is a 28 bits unsigned fixed point
 *	       type. Bits 0-4 are the fractional part and bits 5-27 are the
 *	       integer part.
 * @done: This set to nonzero when the stats are ready
 * @reserved: padding
 *
 * There are 256 bins, at least on 3.x.
 */
struct rkisp2_stats_hist {
	struct v4l2_isp_block_header header;
	__u32 hist_bins[RKISP2_ISP_HIST_BIN_N_MAX];
	__u8 done;
	__u8 reserved[7];
};

/**
 * struct rkisp2_stats_awb - statistics auto white balance data
 *
 * @header: block header (type = RKISP2_STATS_BLOCK_AWB)
 * @counts_r: Counts of red (18-bits)
 * @counts_g: Counts of green (18-bits)
 * @counts_b: Counts of blue (18-bits)
 * @counts_w: Counts of white point (10-bits)
 * @done: This set to nonzero when the stats are ready
 * @reserved: padding
 *
 * TODO Figure out what is being counted
 */
struct rkisp2_stats_awb {
	struct v4l2_isp_block_header header;
	__u32 counts_r[RKISP2_ISP_AWB_COUNTS_SIZE];
	__u32 counts_g[RKISP2_ISP_AWB_COUNTS_SIZE];
	__u32 counts_b[RKISP2_ISP_AWB_COUNTS_SIZE];
	__u16 counts_w[RKISP2_ISP_AWB_COUNTS_SIZE];
	__u8 done;
	__u8 reserved;
};

/**
 * struct rkisp2_stats_bls - statistics black level measured values
 *
 * @header: block header (type = RKISP2_STATS_BLOCK_BLS)
 * @meas_r: Measured black level of the red pixels
 * @meas_gr: Measured black level of the green pixels on red rows
 * @meas_gb: Measured black level of the green pixels on blue rows
 * @meas_b: Measured black level of the blue pixels
 * @done: Nonzero when the BLS block is in measured (auto) mode and the
 *	  values are valid
 * @reserved: padding
 *
 * Unlike struct rkisp2_isp_bls_fixed_val, these are colors, not Bayer
 * positions: the driver maps the A/B/C/D measured registers to R/Gr/Gb/B
 * from the sink Bayer pattern, as vendor rkisp_stats_get_bls_stats() does.
 * In dual-ISP mode they are the mean of the two cores' measurements.
 */
struct rkisp2_stats_bls {
	struct v4l2_isp_block_header header;
	__u16 meas_r;
	__u16 meas_gr;
	__u16 meas_gb;
	__u16 meas_b;
	__u8 done;
	__u8 reserved[7];
};

#define RKISP2_RAWAWB_REGION_NUM	7
#define RKISP2_RAWAWB_MULTIWINDOW_NUM	4
#define RKISP2_RAWAWB_EXC_STAT_NUM	4
#define RKISP2_RAWAWB_YHIST_NUM		8

/**
 * struct rkisp2_stats_rawawb - full ISP30 AWB white-point statistics
 *
 * @header: block header (type = RKISP2_STATS_BLOCK_RAWAWB)
 * @sum_rgain_nor: R gain sum of the white points in the normal region of
 *		   each of the seven detection regions (RAWAWB_SUM_RGAIN_NOR_n)
 * @sum_bgain_nor: B gain sum, normal region (RAWAWB_SUM_BGAIN_NOR_n)
 * @wp_num_nor: White-point count, normal region (RAWAWB_WP_NUM_NOR_n)
 * @sum_rgain_big: R gain sum, big region (RAWAWB_SUM_RGAIN_BIG_n)
 * @sum_bgain_big: B gain sum, big region (RAWAWB_SUM_BGAIN_BIG_n)
 * @wp_num_big: White-point count, big region (RAWAWB_WP_NUM_BIG_n)
 * @wp_num2: Second white-point count per detection region (RAWAWB_WPNUM2_n)
 * @sum_r_nor_multiwindow: R sum, normal region, indexed by light source (see
 *			   the multiwindow note below)
 * @sum_b_nor_multiwindow: B sum, normal region, indexed by light source
 * @wp_nm_nor_multiwindow: White-point count, normal region, indexed by light
 *			   source
 * @sum_r_big_multiwindow: R sum, big region, indexed by light source
 * @sum_b_big_multiwindow: B sum, big region, indexed by light source
 * @wp_nm_big_multiwindow: White-point count, big region, indexed by light
 *			   source
 * @sum_r_exc: R sum of the first four exclusion regions (RAWAWB_SUM_R_EXCn)
 * @sum_b_exc: B sum of the first four exclusion regions
 * @wp_nm_exc: White-point count of the first four exclusion regions
 * @yhist_bin: White-point luma histogram, eight bins (RAWAWB_Y_HIST01..67,
 *	       16 bits per bin and core). It counts only while
 *	       rkisp2_params_rawawb.wp_luma_wei_en[0] is set; it reads 0
 *	       otherwise
 * @done: Nonzero when the measurement of this frame was read
 * @reserved: padding
 *
 * The registers vendor rkisp_stats_get_rawawb_meas_reg() reads, except the
 * 15x15 block RAM: that is RKISP2_STATS_BLOCK_AWB (counts_r/g/b/w), which is
 * filled from the same read of the RAM port. The block is only present
 * while a RKISP2_PARAMS_BLOCK_RAWAWB block has the module enabled. In
 * dual-ISP mode every field is the sum of the two cores.
 *
 * The *_multiwindow arrays are not one slot per multiwindow (board-confirmed
 * on RK3588). Slot L, for L below the programmed light_num, holds the
 * statistic of light source (detection region) L restricted to the main
 * window intersected with the UNION of the multiwindows; a pixel in several
 * multiwindows counts once. Slots at or above light_num are not updated and
 * hold stale values, so do not read them. The window counters are 24 bits
 * wide: the count wraps modulo 2^24, so a slot covering the whole main window
 * (for example wp_nm_big_multiwindow[0] when the multiwindows cover it) is the
 * main-window count wrapped at 24 bits, unlike the wider wp_num_* words.
 */
struct rkisp2_stats_rawawb {
	struct v4l2_isp_block_header header;
	__u32 sum_rgain_nor[RKISP2_RAWAWB_REGION_NUM];
	__u32 sum_bgain_nor[RKISP2_RAWAWB_REGION_NUM];
	__u32 wp_num_nor[RKISP2_RAWAWB_REGION_NUM];
	__u32 sum_rgain_big[RKISP2_RAWAWB_REGION_NUM];
	__u32 sum_bgain_big[RKISP2_RAWAWB_REGION_NUM];
	__u32 wp_num_big[RKISP2_RAWAWB_REGION_NUM];
	__u32 wp_num2[RKISP2_RAWAWB_REGION_NUM];
	__u32 sum_r_nor_multiwindow[RKISP2_RAWAWB_MULTIWINDOW_NUM];
	__u32 sum_b_nor_multiwindow[RKISP2_RAWAWB_MULTIWINDOW_NUM];
	__u32 wp_nm_nor_multiwindow[RKISP2_RAWAWB_MULTIWINDOW_NUM];
	__u32 sum_r_big_multiwindow[RKISP2_RAWAWB_MULTIWINDOW_NUM];
	__u32 sum_b_big_multiwindow[RKISP2_RAWAWB_MULTIWINDOW_NUM];
	__u32 wp_nm_big_multiwindow[RKISP2_RAWAWB_MULTIWINDOW_NUM];
	__u32 sum_r_exc[RKISP2_RAWAWB_EXC_STAT_NUM];
	__u32 sum_b_exc[RKISP2_RAWAWB_EXC_STAT_NUM];
	__u32 wp_nm_exc[RKISP2_RAWAWB_EXC_STAT_NUM];
	__u32 yhist_bin[RKISP2_RAWAWB_YHIST_NUM];
	__u8 done;
	__u8 reserved[3];
};

#define RKISP2_AE_BIG_SUBWIN_NUM	4

/**
 * struct rkisp2_stats_ae_big - big auto exposure window statistics
 *
 * @header: block header (type = RKISP2_STATS_BLOCK_RAWAE1, RAWAE2 or RAWAE3)
 * @sumr: R sum of each of the four subwindows (RAWAE_BIG_WNDn_SUMR)
 * @sumg: G sum of each subwindow
 * @sumb: B sum of each subwindow
 * @mean_r: Mean R of each grid cell, 10 bits
 * @mean_g: Mean G of each grid cell, 12 bits
 * @mean_b: Mean B of each grid cell, 10 bits
 * @done: Nonzero when the measurement of this frame was read
 * @reserved: padding
 *
 * What vendor rkisp_stats_get_rawaebig_meas_reg() reads. The grid is the
 * one the params block's @wnd_num selects (1x1, 5x5 or 15x15), row-major
 * in the first n * n entries. In dual-ISP mode the subwindow sums are the
 * sum of the two cores and each grid cell is the mean of the two half
 * cells that make it up (as for AE lite); entries past n * n are 0 then.
 * Present only while a params block of the same engine has it enabled.
 */
struct rkisp2_stats_ae_big {
	struct v4l2_isp_block_header header;
	__u32 sumr[RKISP2_AE_BIG_SUBWIN_NUM];
	__u32 sumg[RKISP2_AE_BIG_SUBWIN_NUM];
	__u32 sumb[RKISP2_AE_BIG_SUBWIN_NUM];
	__u16 mean_r[RKISP2_ISP_AE_MEAN_MAX_BIG];
	__u16 mean_g[RKISP2_ISP_AE_MEAN_MAX_BIG];
	__u16 mean_b[RKISP2_ISP_AE_MEAN_MAX_BIG];
	__u8 done;
	__u8 reserved;
};

#define RKISP2_AF_GRID_NUM		225

/**
 * struct rkisp2_af_cell - focus values of one cell of the AF 15x15 grid
 *
 * @v1: First vertical filter focus value
 * @v2: Second vertical filter focus value
 * @h1: First horizontal filter focus value
 * @h2: Second horizontal filter focus value
 */
struct rkisp2_af_cell {
	__u32 v1;
	__u32 v2;
	__u32 h1;
	__u32 h2;
};

/**
 * struct rkisp2_stats_af - auto focus measure statistics
 *
 * @header: block header (type = RKISP2_STATS_BLOCK_RAWAF)
 * @int_state: RAWAF_INT_STATE (overflow and line flags)
 * @afm_sum_b: Focus value sum of window B (RAWAF_SUM_B)
 * @afm_lum_b: Luma sum of window B (RAWAF_LUM_B)
 * @highlit_cnt_winb: Highlight pixel count of window B
 * @cells: Window A, 15x15 grid, row-major, four focus values per cell;
 *	   all 0 unless @grid is set
 * @done: Nonzero when the measurement of this frame was read
 * @grid: Nonzero when @cells were read for this frame
 * @reserved: padding
 *
 * What vendor rkisp_stats_get_rawaf_meas_reg() reads. In dual-ISP mode
 * @int_state is the OR of the two cores, the window B sums add up and each
 * grid cell is the sum of the two half cells that make it up. Present only
 * while a RKISP2_PARAMS_BLOCK_RAWAF block has the engine on.
 *
 * The window B sums, @int_state and @done come with every frame. The grid
 * takes 900 register reads in the frame end interrupt (about 186 us on
 * RK3588), so it is read only for a frame whose params buffer carries a
 * RAWAF block with RKISP2_PARAMS_FL_AF_GRID (see struct rkisp2_params_af),
 * and @grid says whether it was.
 */
struct rkisp2_stats_af {
	struct v4l2_isp_block_header header;
	__u32 int_state;
	__u32 afm_sum_b;
	__u32 afm_lum_b;
	__u32 highlit_cnt_winb;
	struct rkisp2_af_cell cells[RKISP2_AF_GRID_NUM];
	__u8 done;
	__u8 grid;
	__u8 reserved[6];
};

/**
 * struct rkisp2_stats_dhaz - dehaze statistics
 *
 * @header: block header (type = RKISP2_STATS_BLOCK_DHAZ)
 * @pic_sumh: DHAZ_SUMH_RD
 * @adp_air_base: Adaptive air light base (DHAZ_ADP_RD0 bits 31:16)
 * @adp_wt: Adaptive weight (DHAZ_ADP_RD0 bits 15:0)
 * @adp_gratio: Adaptive gain ratio (DHAZ_ADP_RD1 bits 31:16)
 * @adp_tmax: Adaptive transmission maximum (DHAZ_ADP_RD1 bits 15:0)
 * @h_rgb_iir: Histogram IIR, HIST_REG0..31, two 16-bit samples per register
 *	       (low half first)
 * @done: Nonzero when this frame's values were read
 * @reserved: padding
 *
 * What vendor rkisp_stats_get_dhaz_stats() reads at every frame end while
 * DHAZ_CTRL has the module enabled. Present only while a
 * RKISP2_PARAMS_BLOCK_DHAZ block has the module on. These are the values a
 * soft write-back (struct rkisp2_params_dhaz @soft_wr_en) feeds back:
 * @adp_wt -> @adp_wt_wr, @adp_air_base -> @adp_air_wr, @adp_tmax ->
 * @adp_tmax_wr, @adp_gratio -> @adp_gratio_wr, @h_rgb_iir -> @hist_wr.
 *
 * In dual-ISP mode the two cores are merged with rkaiq's rule
 * (RkAiqResourceTranslatorV3x::translateAdehazeStats): @pic_sumh is the
 * sum (saturated at 0xffffffff), the four adp values are the mean, and
 * each @h_rgb_iir sample is the mean weighted by each core's pic_sumh,
 * clipped at 1023 (the plain mean when both sums are 0).
 */
struct rkisp2_stats_dhaz {
	struct v4l2_isp_block_header header;
	__u32 pic_sumh;
	__u16 adp_air_base;
	__u16 adp_wt;
	__u16 adp_gratio;
	__u16 adp_tmax;
	__u16 h_rgb_iir[RKISP2_DHAZ_HIST_IIR_NUM];
	__u8 done;
	__u8 reserved[3];
};

#define RKISP2_STATS_MAX_SIZE					\
	(sizeof(struct rkisp2_stats_ae_lite)			+\
	sizeof(struct rkisp2_stats_hist) * 4			+\
	sizeof(struct rkisp2_stats_awb)				+\
	sizeof(struct rkisp2_stats_bls)				+\
	sizeof(struct rkisp2_stats_rawawb)			+\
	sizeof(struct rkisp2_stats_ae_big) * 3			+\
	sizeof(struct rkisp2_stats_af)				+\
	sizeof(struct rkisp2_stats_dhaz))

/*---------- Parameters ------------*/

/**
 * enum rkisp2_params_block_type - RkISP2 extensible params block types
 *
 * @RKISP2_PARAMS_BLOCK_BLS: Black level subtraction
 * @RKISP2_PARAMS_BLOCK_AWB_GAINS: AWB gains
 * @RKISP2_PARAMS_BLOCK_CSM: Color conversion coefficients (in the ISP block)
 * @RKISP2_PARAMS_BLOCK_CCM: Color correction matrix (in the CCM block)
 * @RKISP2_PARAMS_BLOCK_GOC: Gamma out correction
 * @RKISP2_PARAMS_BLOCK_LSC: Lens shading correction
 * @RKISP2_PARAMS_BLOCK_CROP: Crop config
 * @RKISP2_PARAMS_BLOCK_AE_LITE: AE measurement config (lite)
 * @RKISP2_PARAMS_BLOCK_HIST_LITE: Histogram measurement config (lite)
 * @RKISP2_PARAMS_BLOCK_HIST_BIG0: Histogram measurement config (zeroth big block)
 * @RKISP2_PARAMS_BLOCK_HIST_BIG1: Histogram measurement config (first big block)
 * @RKISP2_PARAMS_BLOCK_HIST_BIG2: Histogram measurement config (second big block)
 * @RKISP2_PARAMS_BLOCK_AWB_MEAS: AWB measurements config
 * @RKISP2_PARAMS_BLOCK_DEBAYER: Debayer filter coefficients
 * @RKISP2_PARAMS_BLOCK_SDG: Sensor degamma (gamma in)
 * @RKISP2_PARAMS_BLOCK_CPROC: Contrast, brightness, saturation, hue
 * @RKISP2_PARAMS_BLOCK_IE: Image effects
 * @RKISP2_PARAMS_BLOCK_CGC: Color gamut compression
 * @RKISP2_PARAMS_BLOCK_GAIN: ISP gain, shared by later modules
 * @RKISP2_PARAMS_BLOCK_DPCC: Defective pixel cluster correction (3 instances)
 * @RKISP2_PARAMS_BLOCK_GIC: Green imbalance correction
 * @RKISP2_PARAMS_BLOCK_BAYNR: Bayer 2D noise reduction
 * @RKISP2_PARAMS_BLOCK_YNR: Luma noise reduction
 * @RKISP2_PARAMS_BLOCK_CNR: Chroma noise reduction
 * @RKISP2_PARAMS_BLOCK_SHARP: Sharpening
 * @RKISP2_PARAMS_BLOCK_DRC: Dynamic range compression (tone mapping)
 * @RKISP2_PARAMS_BLOCK_DHAZ: Dehaze and contrast enhancement
 * @RKISP2_PARAMS_BLOCK_3DLUT: 3D color lookup table
 * @RKISP2_PARAMS_BLOCK_RAWAWB: Full ISP30 AWB measurement
 * @RKISP2_PARAMS_BLOCK_RAWAE1: Big AE window 1 (RAWAE_BIG2 registers)
 * @RKISP2_PARAMS_BLOCK_RAWAE2: Big AE window 2 (RAWAE_BIG3 registers)
 * @RKISP2_PARAMS_BLOCK_RAWAE3: Big AE window 3 (RAWAE_BIG1 registers)
 * @RKISP2_PARAMS_BLOCK_RAWAF: Auto focus measure (RAWAF)
 * @RKISP2_PARAMS_BLOCK_CAC: Chromatic aberration correction (PSF mesh DMA)
 * @RKISP2_PARAMS_BLOCK_LDCH: Horizontal lens distortion correction (mesh DMA)
 * @RKISP2_PARAMS_BLOCK_BAY3D: Bayer 3D (temporal) noise reduction
 * @RKISP2_PARAMS_BLOCK_HDRMGE: HDR merge (inert until two exposures are fed)
 */
enum rkisp2_params_block_type {
	RKISP2_PARAMS_BLOCK_BLS,
	RKISP2_PARAMS_BLOCK_AWB_GAINS,
	RKISP2_PARAMS_BLOCK_CSM,
	RKISP2_PARAMS_BLOCK_CCM,
	RKISP2_PARAMS_BLOCK_GOC,
	RKISP2_PARAMS_BLOCK_LSC,
	RKISP2_PARAMS_BLOCK_CROP,
	RKISP2_PARAMS_BLOCK_AE_LITE,
	RKISP2_PARAMS_BLOCK_HIST_LITE,
	RKISP2_PARAMS_BLOCK_HIST_BIG0,
	RKISP2_PARAMS_BLOCK_HIST_BIG1,
	RKISP2_PARAMS_BLOCK_HIST_BIG2,
	RKISP2_PARAMS_BLOCK_AWB_MEAS,
	RKISP2_PARAMS_BLOCK_DEBAYER,
	RKISP2_PARAMS_BLOCK_SDG,
	RKISP2_PARAMS_BLOCK_CPROC,
	RKISP2_PARAMS_BLOCK_IE,
	RKISP2_PARAMS_BLOCK_CGC,
	RKISP2_PARAMS_BLOCK_GAIN,
	RKISP2_PARAMS_BLOCK_DPCC,
	RKISP2_PARAMS_BLOCK_GIC,
	RKISP2_PARAMS_BLOCK_BAYNR,
	RKISP2_PARAMS_BLOCK_YNR,
	RKISP2_PARAMS_BLOCK_CNR,
	RKISP2_PARAMS_BLOCK_SHARP,
	RKISP2_PARAMS_BLOCK_DRC,
	RKISP2_PARAMS_BLOCK_DHAZ,
	RKISP2_PARAMS_BLOCK_3DLUT,
	RKISP2_PARAMS_BLOCK_RAWAWB,
	RKISP2_PARAMS_BLOCK_RAWAE1,
	RKISP2_PARAMS_BLOCK_RAWAE2,
	RKISP2_PARAMS_BLOCK_RAWAE3,
	RKISP2_PARAMS_BLOCK_RAWAF,
	RKISP2_PARAMS_BLOCK_CAC,
	RKISP2_PARAMS_BLOCK_LDCH,
	RKISP2_PARAMS_BLOCK_BAY3D,
	RKISP2_PARAMS_BLOCK_HDRMGE,
};

/**
 * struct rkisp2_isp_window -  measurement window.
 *
 * Measurements are calculated per window inside the frame.
 * This struct represents a window for a measurement.
 *
 * @h_offs: the horizontal offset of the window from the left of the frame in pixels.
 * @v_offs: the vertical offset of the window from the top of the frame in pixels.
 * @h_size: the horizontal size of the window in pixels
 * @v_size: the vertical size of the window in pixels.
 */
struct rkisp2_isp_window {
	__u16 h_offs;
	__u16 v_offs;
	__u16 h_size;
	__u16 v_size;
};

/**
 * struct rkisp2_isp_bls_fixed_val - BLS fixed subtraction values
 *
 * These are signed 13-bit (-4096 to +4095).
 *
 * @a: Fixed black level value for Bayer channel 0
 * @b: Fixed black level value for Bayer channel 1
 * @c: Fixed black level value for Bayer channel 2
 * @d: Fixed black level value for Bayer channel 3
 */
struct rkisp2_isp_bls_fixed_val {
	__s16 a;
	__s16 b;
	__s16 c;
	__s16 d;
};

/**
 * struct rkisp2_isp_awb_gains - Auto white balance gain in the ISP block
 *
 * All fields in this struct are 16 bit, where:
 * 0x100h = 1, unsigned integer value, range 0 to 63 with 8 bit fractional part.
 *
 * This leaves the upper two msb unaccounted for; it is unknown if these are
 * unused or misdocumented.
 *
 * TODO investigate the upper two bits
 *
 * @r: gain value for red component.
 * @gr: gain value for green component in red line.
 * @b: gain value for blue component.
 * @gb: gain value for green component in blue line.
 */
struct rkisp2_isp_awb_gains {
	__u16 r;
	__u16 gr;
	__u16 b;
	__u16 gb;
};

/**
 * struct rkisp2_isp_color_cc - Color coefficients
 *
 * @r: Red coefficient
 * @g: Green coefficient
 * @b: Blue coefficient
 */
struct rkisp2_isp_color_cc {
	__u8 r;
	__u8 g;
	__u8 b;
};

/**
 * struct rkisp2_isp_awb_color_quad - Group of RGB and luminance for AWB
 *
 * TODO redesign this?
 *
 * @r: Red
 * @g: Green
 * @b: Blue
 * @y: Y (luminance)
 */
struct rkisp2_isp_awb_color_quad {
	__u8 r;
	__u8 g;
	__u8 b;
	__u8 y;
};

/**
 * struct rkisp2_params_bls - RkISP2 params BLS config
 *
 * RkISP2 parameters Black Level Subtraction configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_BLS`.
 *
 * TODO Check if auto-mode and window selection is for both blocks or just for
 * one block (it might be the same as 2.x)
 *
 * @header: The RkISP2 parameters block header
 * @enable_auto: Automatic mode activated means that the measured values
 *		 are subtracted. Otherwise the fixed subtraction
 *		 values will be subtracted.
 * @enabled_windows: enabled window (bit 0 for window 1, bit 1 for window 2)
 * @bls_window1: Measurement window 1 size
 * @bls_window2: Measurement window 2 size
 * @bls_samples: Set amount of measured pixels for each Bayer position
 *		 (A, B, C and D) to 2^bls_samples. (TODO needs confirmation)
 * @bls1_en: Nonzero enables the second subtractor (BLS1) with
 *	     @bls1_fixed_val. Zero leaves BLS1 off, as before this field
 *	     existed.
 * @bls_fixed_val: Black Level Subtraction fixed values for the BLS module at
 *		   the front of the pipeline
 * @bls1_fixed_val: Black Level Subtraction fixed values for the BLS module after
 *		    bayer noise reduction. Same Bayer positions as
 *		    @bls_fixed_val; the driver does not swizzle them.
 * @reserved1: padding
 *
 * The measure windows are full-frame coordinates. In dual-ISP mode the
 * driver splits them between the two cores.
 */
struct rkisp2_params_bls {
	struct v4l2_isp_params_block_header header;
	__u8 enable_auto;
	__u8 enabled_windows;
	struct rkisp2_isp_window bls_window1;
	struct rkisp2_isp_window bls_window2;
	__u8 bls_samples;
	__u8 bls1_en;
	struct rkisp2_isp_bls_fixed_val bls_fixed_val;
	struct rkisp2_isp_bls_fixed_val bls1_fixed_val;
	__u8 reserved1[4];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_awb_gains - RKISP2 params AWB gains config
 *
 * RkISP2 parameters auto white balance gains configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_AWB_GAINS`.
 *
 * TODO investigate what the different blocks mean
 *
 * Block 0 is equivalent to the awb gains block on 2.x, but blocks 1 and
 * 2 do not exist on 2.x.
 *
 * @header: The RkISP2 parameters block header
 * @gains: Gains configuration for block i
 */
struct rkisp2_params_awb_gains {
	struct v4l2_isp_params_block_header header;
	struct rkisp2_isp_awb_gains gains[3];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_csm - Configuration used by Color Space Conversion
 *
 * RkISP2 parameters histogram configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_CSM`.
 *
 * @header: The RkISP2 parameters block header
 * @coeff: color correction matrix. Values are 9-bit signed fixed-point numbers with 2 bit integer
 *		and 7 bit fractional part, ranging from -2 (0x100) to +1.992 (0x0FF). 0 is
 *		represented by 0x000 and a coefficient value of 1 as 0x080.
 * @y_offset: Y offset, 6 bits, packed into bits 29:24 of the first
 *	      coefficient register (vendor csm_y_offset)
 * @c_offset: C offset, 8 bits, packed into bits 23:16 of the first
 *	      coefficient register (vendor csm_c_offset)
 * @full_range: Nonzero sets the CSM Y and C full-range bits in ISP_CTRL, as
 *		vendor isp_csm_config() always does. Zero leaves them as
 *		stream start set them from the source pad quantization.
 * @reserved: padding
 *
 * The offsets are always written. Zero offsets are what this block wrote
 * before the fields existed, because the first coefficient register was
 * written with the coefficient alone.
 */
struct rkisp2_params_csm {
	struct v4l2_isp_params_block_header header;
	__u16 coeff[3][3];
	__u8 y_offset;
	__u8 c_offset;
	__u8 full_range;
	__u8 reserved[3];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_ccm - Configuration used by Color Correction Matrix
 *
 * RkISP2 parameters histogram configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_CCM`.
 *
 * @header: The RkISP2 parameters block header
 * @high_y_alpha_adj_en: Enable CCM high Y alpha adjustment (TODO figure out what this does)
 * @reserved: padding
 * @coeff: color correction matrix. Values are 11-bit signed fixed-point numbers with 4 bit integer
 *		and 7 bit fractional part, ranging from -8 (0x400) to +7.992 (0x3FF). 0 is
 *		represented by 0x000 and a coefficient value of 1 as 0x080. The
 *		value is expanded 128 times (TODO figure out what this means).
 * @offset: Red, Green, Blue offsets for the color correction matrix. 12-bits
 *	    wide ranging from -4096 to 4095, but only for red; green and blue are 11-bit
 *	    signed fixed-point like coeff, but are still 12-bits wide.
 * @y_coeff: Red, Green, Blue coefficients for RGB2Y calculation. red and green
 *	     are 11-bits wide and blue is 12-bits wide. The value is expanded 128 times.
 * @alp: CCM curve y-axis point definition for ccm input pixel's luminance.
 *       11-bit unsigned ranging from 0 to 1024. The value is expanded 128 times.
 * @inflection_point: Inflection point of the ccm alpha interpolation curve.
 *		      The inflection point is 2^inflection_point. Since the maximum y-value is
 *		      1024, the maximum value of this field is expected to be 10 (0xa), but the
 *		      documentation says 4'b10.
 * @reserved1: padding
 */
struct rkisp2_params_ccm {
	struct v4l2_isp_params_block_header header;
	__u8 high_y_alpha_adj_en;
	__u8 reserved;
	__u16 coeff[3][3];
	__u16 offset[3];
	__u16 y_coeff[3];
	__u16 alp[17];
	__u8 inflection_point;
	__u8 reserved1[5];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_goc - Configuration used by Gamma Out correction
 *
 * RkISP2 parameters gamma out correction configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_GOC`.
 *
 * @header: The RkISP2 parameters block header
 * @mode: goc mode (from enum rkisp2_isp_goc_mode), GAMMA_OUT_CTRL bit 1
 * @segments: segments mode (from enum rkisp2_isp_goc_segments),
 *	      GAMMA_OUT_CTRL bit 2. Independent of @mode, as in vendor
 *	      isp_goc_config() (equ_segm and finalx4_dense_en).
 * @offset: offset value of the gamma out curve
 * @gamma_y: gamma out curve y-axis for all color components
 * @reserved: padding
 *
 * The number of entries of @gamma_y depends on the segments mode. The entries
 * are 12-bit unsigned.
 */
struct rkisp2_params_goc {
	struct v4l2_isp_params_block_header header;
	__u8 mode;
	__u8 segments;
	__u16 offset;
	__u16 gamma_y[RKISP2_ISP_GAMMA_OUT_MAX_SEGMENTS];
	__u8 reserved[2];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_lsc - Configuration used by Lens shading correction
 *
 * RkISP2 parameters lens shading correction configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_LSC`.
 *
 * The LSC module on the rkisp2 two tables: the 0th table and the 1th table.
 * They can be programmed independently and (somewhat) simultaneously, and can be
 * swapped by setting a single register. Hence the UAPI here is designed so
 * that all these components can be controlled independently.
 *
 * In the first dimension of {r,gr,gb,b}_data_tbl we can designate which table
 * to write the data to. write_table is then used to signal whether to write
 * the data, and this can be controlled for both tables. active_table chooses
 * which table to activate. set_active_table_when signals whether to set the
 * active_table before or after programming the table. This allows
 * optimizations such as setting a future table in one parameter buffer while
 * swapping before setting it.
 *
 * This design gives us more control. For example, if we want to only program
 * the 0th table without modifying the 1th table, we do not need to also
 * populate the 1th table and we can use write_table to designate that we only
 * want to program the 0th table. We can also swap tables without needing to
 * re-populate the tables by setting active_table and unsetting write_table.
 *
 * {x,y}_sizes designates the grid of the LSC, and the table entries above
 * correspond to the *vertices* of the grid. {x,y}_grads control the bilinear
 * interpolation within the grid.
 *
 * @header: The RkISP2 parameters block header
 * @r_data_tbl: Sample table red
 * @gr_data_tbl: Sample table green (red)
 * @gb_data_tbl: Sample table green (blue)
 * @b_data_tbl: Sample table blue
 * @write_table: Set to 1 to signal to write the respective table from above
 * @active_table: Choose which of the two tables is active (0 or 1)
 * @set_active_table_when: From rkisp2_isp_set_active_table_when; switch to the
 *			   active table before or after programming the table
 * @x_sizes: Sizes x
 * @y_sizes: Sizes y
 * @x_grads: Gradients x
 * @y_grads: Gradients y
 * @window_mode: From enum rkisp2_isp_lsc_config
 * @reserved: padding
 */
struct rkisp2_params_lsc {
	struct v4l2_isp_params_block_header header;

	__u16 r_data_tbl[2][RKISP2_ISP_LSC_SAMPLES_MAX][RKISP2_ISP_LSC_SAMPLES_MAX];
	__u16 gr_data_tbl[2][RKISP2_ISP_LSC_SAMPLES_MAX][RKISP2_ISP_LSC_SAMPLES_MAX];
	__u16 gb_data_tbl[2][RKISP2_ISP_LSC_SAMPLES_MAX][RKISP2_ISP_LSC_SAMPLES_MAX];
	__u16 b_data_tbl[2][RKISP2_ISP_LSC_SAMPLES_MAX][RKISP2_ISP_LSC_SAMPLES_MAX];
	__u8 write_table[2];
	__u8 active_table;
	__u8 set_active_table_when;

	__u16 x_sizes[RKISP2_ISP_LSC_SECTORS_TBL_SIZE_MAX];
	__u16 y_sizes[RKISP2_ISP_LSC_SECTORS_TBL_SIZE_MAX];
	__u16 x_grads[RKISP2_ISP_LSC_SECTORS_TBL_SIZE_MAX];
	__u16 y_grads[RKISP2_ISP_LSC_SECTORS_TBL_SIZE_MAX];

	__u8 window_mode;
	__u8 reserved[3];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_crop - Crop configuration
 *
 * RkISP2 parameters crop configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_CROP`.
 * This block is responsible for configuring main and self path crops. The
 * driver will automatically compute the scaling factors for the resizer and
 * any format conversions (eg. for converting subsampling factors).
 *
 * @header: The RkISP2 parameters block header
 * @crop_en: Enable bits for main path and self path crop below. Comes from enum rkisp2_isp_crop_en
 * @reserved: padding
 * @mp_crop: Crop window for the main path, relative to the ISP source format size
 * @sp_crop: Crop window for the self path, relative to the ISP source format size
 * @reserved1: padding
 */
struct rkisp2_params_crop {
	struct v4l2_isp_params_block_header header;
	__u8 crop_en;
	__u8 reserved;
	struct rkisp2_isp_window mp_crop;
	struct rkisp2_isp_window sp_crop;
	__u8 reserved1[6];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_ae_lite - RKISP2 params AE lite config
 *
 * RkISP2 parameters auto exposure measurement configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_AE_LITE`.
 *
 * TODO change window_num to enum?
 *
 * @header: The RkISP2 parameters block header
 * @window_num: 0 for 1x1, 1 for 5x5
 * @rawae_sel: Tap the AE engines measure, VI_ISP_PATH RAWAE012_SEL (2 bits,
 *	       vendor rawae_sel). Zero is the reset tap the driver used
 *	       before this field existed.
 * @meas_window: Size of measurement window. First window for 5x5.
 * @reserved1: padding
 */
struct rkisp2_params_ae_lite {
	struct v4l2_isp_params_block_header header;
	__u8 window_num;
	__u8 rawae_sel;
	struct rkisp2_isp_window meas_window;
	__u8 reserved1[6];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_hist_lite RKISP2 params histogram lite config
 *
 * RkISP2 parameters histogram configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_HIST_LITE`.
 *
 * @header: The RkISP2 parameters block header
 * @data_sel: Data selection mode (from enum rkisp2_isp_histogram_data_sel)
 * @mode: Histogram mode (from enum rkisp2_isp_histogram_mode)
 * @stepsize: Predivider (count every <stepsize> pixel)
 * @reserved: padding
 * @waterline: Waterline for region statics
 * @coeffs: Coefficients for raw2y formula
 * @reserved1: padding
 * @meas_window: Size of first measurement subwindow
 * @weights: Weights
 * @reserved2: padding
 */
struct rkisp2_params_hist_lite {
	struct v4l2_isp_params_block_header header;
	__u8 data_sel;
	__u8 mode;
	__u8 stepsize;
	__u8 reserved;
	__u16 waterline;
	struct rkisp2_isp_color_cc coeffs;
	__u8 reserved1;
	struct rkisp2_isp_window meas_window;
	__u8 weights[RKISP2_ISP_HIST_WEIGHT_GRIDS_SIZE_LITE];
	__u8 reserved2[5];
} __attribute__((aligned(8)));

/**
 * Same as struct rkisp2_params_hist_lite but for big channel
 *
 * RkISP2 parameters histogram configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_HIST_BIG{0,1,2}`.
 *
 * @window_num: 0 or 1 for 5x5, 2 or 3 for 15x15
 *
 * @weights is dense in the grid that @window_num selects: the first 25
 * entries for 5x5, all 225 for 15x15, row-major.
 */
struct rkisp2_params_hist_big {
	struct v4l2_isp_params_block_header header;
	__u8 data_sel;
	__u8 mode;
	__u8 stepsize;
	__u8 window_num;
	__u16 waterline;
	struct rkisp2_isp_color_cc coeffs;
	__u8 reserved1;
	struct rkisp2_isp_window meas_window;
	__u8 weights[RKISP2_ISP_HIST_WEIGHT_GRIDS_SIZE_BIG];
	__u8 reserved2[5];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_awb_meas - Configuration used by rawawb
 *
 * RkISP2 parameters AWB measurement configuration block.
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_AWB_MEAS`.
 *
 * @header: The RkISP2 parameters block header
 * @meas_window: Size of first measurement subwindow (13 bits)
 * @limits: Limits for white point detection [min, max] (8 bits)
 * @weights: Weights (6-bits)
 * @reserved: padding
 */
struct rkisp2_params_awb_meas {
	struct v4l2_isp_params_block_header header;
	struct rkisp2_isp_window meas_window;
	struct rkisp2_isp_awb_color_quad limits[2];
	__u8 weights[RKISP2_ISP_AWB_COUNTS_SIZE];
	__u8 reserved[7];
} __attribute__((aligned(8)));

#define RKISP2_ISP_DEGAMMA_CURVE_SIZE	17

/**
 * struct rkisp2_params_debayer - Debayer configuration
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_DEBAYER`.
 * The enable bit is left set when this block is absent, so a stream that
 * does not send it keeps the filter the ISP turned on at start.
 *
 * @header: The RkISP2 parameters block header
 * @filter1_coe: Green interpolation filter 1. Index 0 is coefficient 1
 *		 (vendor filter1_coe1), index 4 is coefficient 5. This is
 *		 intentional: there is no coefficient 0, so do not shift the
 *		 array to make the index match the vendor name.
 * @filter2_coe: Green interpolation filter 2. Same convention as
 *		 @filter1_coe: index 0 is coefficient 1.
 */
struct rkisp2_params_debayer {
	struct v4l2_isp_params_block_header header;
	__u8 filter_c_en;
	__u8 filter_g_en;
	__u8 thed0;
	__u8 thed1;
	__u8 dist_scale;
	__u8 max_ratio;
	__u8 clip_en;
	__u8 gain_offset;
	__u8 filter1_coe[5];
	__u8 filter2_coe[5];
	__u8 offset;
	__u8 shift_num;
	__u8 order_min;
	__u8 order_max;
	__u16 hf_offset;
	__u8 reserved[2];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_sdg - Sensor degamma configuration
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_SDG`.
 *
 * @header: The RkISP2 parameters block header
 * @gamma_dx0: Sample spacing, low segment
 * @gamma_dx1: Sample spacing, high segment
 * @curve_r: Red curve, 17 samples
 * @curve_g: Green curve, 17 samples
 * @curve_b: Blue curve, 17 samples
 *
 * Samples are __u16 like vendor isp2x_sdg_cfg. Each sample has its own
 * register (GAMMA_{R,G,B}_Y_0..16), as in vendor isp_sdg_config().
 */
struct rkisp2_params_sdg {
	struct v4l2_isp_params_block_header header;
	__u32 gamma_dx0;
	__u32 gamma_dx1;
	__u16 curve_r[RKISP2_ISP_DEGAMMA_CURVE_SIZE];
	__u16 curve_g[RKISP2_ISP_DEGAMMA_CURVE_SIZE];
	__u16 curve_b[RKISP2_ISP_DEGAMMA_CURVE_SIZE];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_cproc - Contrast processing
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_CPROC`.
 * Full-range versus limited-range output follows the last CGC block.
 *
 * @header: The RkISP2 parameters block header
 */
struct rkisp2_params_cproc {
	struct v4l2_isp_params_block_header header;
	__u8 contrast;
	__u8 brightness;
	__u8 saturation;
	__u8 hue;
	__u8 reserved[4];
} __attribute__((aligned(8)));

/*
 * effect values match V4L2_COLORFX_* (checked against the 7.3
 * v4l2-controls.h). The driver asserts this at build time.
 */
#define RKISP2_IE_EFFECT_NONE		0
#define RKISP2_IE_EFFECT_BW		1
#define RKISP2_IE_EFFECT_SEPIA		2
#define RKISP2_IE_EFFECT_NEGATIVE	3
#define RKISP2_IE_EFFECT_EMBOSS		4
#define RKISP2_IE_EFFECT_SKETCH		5
#define RKISP2_IE_EFFECT_SKY_BLUE	6
#define RKISP2_IE_EFFECT_GRASS_GREEN	7
#define RKISP2_IE_EFFECT_SKIN_WHITEN	8
#define RKISP2_IE_EFFECT_VIVID		9
#define RKISP2_IE_EFFECT_AQUA		10
#define RKISP2_IE_EFFECT_ART_FREEZE	11
#define RKISP2_IE_EFFECT_SILHOUETTE	12
#define RKISP2_IE_EFFECT_SOLARIZATION	13
#define RKISP2_IE_EFFECT_ANTIQUE	14
#define RKISP2_IE_EFFECT_SET_CBCR	15

/**
 * struct rkisp2_params_ie - Image effect configuration
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_IE`.
 *
 * @header: The RkISP2 parameters block header
 * @effect: One of RKISP2_IE_EFFECT_*
 * @color_sel: Color-select mask for the aqua effect
 * @eff_tint: Tint for the set-cbcr effect
 * @eff_mat: Effect matrices. Emboss uses 0..2, sketch uses 2..4
 */
struct rkisp2_params_ie {
	struct v4l2_isp_params_block_header header;
	__u32 effect;
	__u32 color_sel;
	__u32 eff_tint;
	__u32 eff_mat[5];
	__u32 reserved;
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_cgc - Color gamut compression
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_CGC`.
 * yuv_limit selects limited-range YUV and is what CPROC and image
 * effects consult afterwards. Send this block before those two.
 *
 * As in vendor isp_cgc_config(), limited range is applied through CPROC,
 * not the CGC limit bit: yuv_limit sets CPROC_CTRL to enable plus Y-in
 * full range, which turns CPROC on.
 *
 * @header: The RkISP2 parameters block header
 * @yuv_limit: Non-zero for limited-range YUV
 * @ratio_en: Enable the CGC ratio bit
 */
struct rkisp2_params_cgc {
	struct v4l2_isp_params_block_header header;
	__u8 yuv_limit;
	__u8 ratio_en;
	__u8 reserved[6];
} __attribute__((aligned(8)));

/*
 * ISP3X_GAIN_CTRL consumer bits. The module enable bit is added by the
 * driver when any accepted bit is set. The driver ignores a bit until the
 * consuming module is wired: LSC, DRC, dehaze, the 3D LUT and Bayer 3DNR
 * are accepted. RKISP2_GAIN_HDRMGE is never taken from this block: the
 * HDRMGE block sets it itself once two exposures are fed.
 */
#define RKISP2_GAIN_HDRMGE	(1U << 1)
#define RKISP2_GAIN_BAY3D	(1U << 4)
#define RKISP2_GAIN_LSC		(1U << 8)
#define RKISP2_GAIN_DRC		(1U << 12)
#define RKISP2_GAIN_DHAZ	(1U << 16)
#define RKISP2_GAIN_3DLUT	(1U << 20)

/**
 * struct rkisp2_params_gain - ISP gain configuration
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_GAIN`.
 * The gain block feeds LSC, Bayer 3DNR, DRC, dehaze, 3D LUT, and HDR
 * merge. Hardware ignores the gain unless @consumers names one of them.
 *
 * @header: The RkISP2 parameters block header
 * @g0: Gain 0, 18 bits
 * @g1: Gain 1
 * @g2: Gain 2
 * @consumers: OR of RKISP2_GAIN_*
 */
struct rkisp2_params_gain {
	struct v4l2_isp_params_block_header header;
	__u32 g0;
	__u16 g1;
	__u16 g2;
	__u32 consumers;
} __attribute__((aligned(8)));

/*
 * DPCC. ISP30 has three identical instances (registers at 0x3400, 0x3500 and
 * 0x3600). Vendor isp_dpcc_config() writes the same values to all three, so one
 * struct describes them; @instances picks which of them it is applied to.
 *
 * Bits of the 6-bit method masks (the vendor *_enable and sw_rk_*_en bytes),
 * one mask for the green and one for the red/blue pixels of each set:
 */
#define RKISP2_DPCC_METHOD_PG		(1U << 0)	/* peak gradient */
#define RKISP2_DPCC_METHOD_LC		(1U << 1)	/* line check */
#define RKISP2_DPCC_METHOD_RO		(1U << 2)	/* rank order */
#define RKISP2_DPCC_METHOD_RND		(1U << 3)	/* rank neighbor difference */
#define RKISP2_DPCC_METHOD_RG		(1U << 4)	/* rank gradient */
#define RKISP2_DPCC_METHOD_RK		(1U << 5)	/* Rockchip method */

/* @mode bits (DPCC_MODE without the enable bit) */
#define RKISP2_DPCC_MODE_GRAYSCALE	(1U << 1)
#define RKISP2_DPCC_MODE_STAGE1_EN	(1U << 2)

/* @output_mode bits (DPCC_OUTPUT_MODE) */
#define RKISP2_DPCC_OUT_INCL_G_CENTER	(1U << 0)
#define RKISP2_DPCC_OUT_INCL_RB_CENTER	(1U << 1)
#define RKISP2_DPCC_OUT_G_3X3		(1U << 2)
#define RKISP2_DPCC_OUT_RB_3X3		(1U << 3)
#define RKISP2_DPCC_OUT_DPCC_OUTPUT_SEL	(1U << 4)
#define RKISP2_DPCC_OUT_RK_OUT_SEL(x)	(((x) & 3U) << 5)

/* @set_use bits (DPCC_SET_USE) */
#define RKISP2_DPCC_SET_USE_1		(1U << 0)
#define RKISP2_DPCC_SET_USE_2		(1U << 1)
#define RKISP2_DPCC_SET_USE_3		(1U << 2)
#define RKISP2_DPCC_SET_USE_FIX		(1U << 3)

/* @bpt_ctrl bits (DPCC_BPT_CTRL) */
#define RKISP2_DPCC_BPT_DET_EN		(1U << 0)
#define RKISP2_DPCC_BPT_COR_EN		(1U << 1)
#define RKISP2_DPCC_BPT_USE_SET_1	(1U << 4)
#define RKISP2_DPCC_BPT_USE_SET_2	(1U << 5)
#define RKISP2_DPCC_BPT_USE_SET_3	(1U << 6)
#define RKISP2_DPCC_BPT_USE_FIX_SET	(1U << 7)
#define RKISP2_DPCC_BPT_INCL_G_CENTER	(1U << 8)
#define RKISP2_DPCC_BPT_INCL_RB_CENTER	(1U << 9)
#define RKISP2_DPCC_BPT_G_3X3		(1U << 10)
#define RKISP2_DPCC_BPT_RB_3X3		(1U << 11)

/* Defined @bpt_ctrl bits; bits 2, 3 and 12 to 15 are not used by the hardware */
#define RKISP2_DPCC_BPT_MASK		0x0ff3

#define RKISP2_DPCC_INSTANCES		3
#define RKISP2_DPCC_PDAF_POINTS		16
#define RKISP2_DPCC_BPT_MAX		64

/**
 * struct rkisp2_params_dpcc_set - One DPCC method set
 *
 * Field order follows the vendor register packing (isp_dpcc_config()), green
 * first. All fields are 8 bits wide in the registers except the three 2-bit
 * ones noted below.
 *
 * @line_thr_g: Line check threshold, green
 * @line_thr_rb: Line check threshold, red/blue
 * @mindis_g: Line check minimum distance, green
 * @mindis_rb: Line check minimum distance, red/blue
 * @line_mad_fac_g: Line check MAD factor, green
 * @line_mad_fac_rb: Line check MAD factor, red/blue
 * @dis_scale_max: Line check distance scale, maximum
 * @dis_scale_min: Line check distance scale, minimum
 * @pg_fac_g: Peak gradient factor, green
 * @pg_fac_rb: Peak gradient factor, red/blue
 * @rnd_thr_g: Rank neighbor difference threshold, green
 * @rnd_thr_rb: Rank neighbor difference threshold, red/blue
 * @rg_fac_g: Rank gradient factor, green
 * @rg_fac_rb: Rank gradient factor, red/blue
 * @methods_g: Enabled methods for green, OR of RKISP2_DPCC_METHOD_* (6 bits)
 * @methods_rb: Enabled methods for red/blue, same bits (6 bits)
 * @ro_lim_g: Rank order limit, green (2 bits)
 * @ro_lim_rb: Rank order limit, red/blue (2 bits)
 * @rnd_offs_g: Rank neighbor difference offset, green (2 bits)
 * @rnd_offs_rb: Rank neighbor difference offset, red/blue (2 bits)
 */
struct rkisp2_params_dpcc_set {
	__u8 line_thr_g;
	__u8 line_thr_rb;
	__u8 mindis_g;
	__u8 mindis_rb;
	__u8 line_mad_fac_g;
	__u8 line_mad_fac_rb;
	__u8 dis_scale_max;
	__u8 dis_scale_min;
	__u8 pg_fac_g;
	__u8 pg_fac_rb;
	__u8 rnd_thr_g;
	__u8 rnd_thr_rb;
	__u8 rg_fac_g;
	__u8 rg_fac_rb;
	__u8 methods_g;
	__u8 methods_rb;
	__u8 ro_lim_g;
	__u8 ro_lim_rb;
	__u8 rnd_offs_g;
	__u8 rnd_offs_rb;
};

/** struct rkisp2_params_dpcc_point - One PDAF point position, in pixels */
struct rkisp2_params_dpcc_point {
	__u8 x;
	__u8 y;
};

/** struct rkisp2_params_dpcc_bp - One entry of the bad-pixel table */
struct rkisp2_params_dpcc_bp {
	__u16 h;
	__u16 v;
};

/**
 * struct rkisp2_params_dpcc - Defective pixel cluster correction
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_DPCC`.
 * With V4L2_ISP_PARAMS_FL_BLOCK_ENABLE the block is programmed and the
 * module enable bit of every selected instance is set. With
 * V4L2_ISP_PARAMS_FL_BLOCK_DISABLE only that enable bit is cleared and
 * the method sets stay as written. Without either flag nothing happens.
 *
 * The bad-pixel table is part of the block: the driver writes
 * @bpt_count entries through BPT_ADDR/BPT_DATA, no pointer is involved.
 * A block with @bpt_count above RKISP2_DPCC_BPT_MAX or an @instances
 * with bits outside 0x7 is ignored whole. The registers do not take the
 * vendor's separate "bp_cnt" write (a status counter), so it is not here.
 *
 * @header: The RkISP2 parameters block header
 * @instances: Bit n selects DPCC instance n (n = 0..2). 0 selects all three.
 * @mode: OR of RKISP2_DPCC_MODE_*
 * @output_mode: OR of RKISP2_DPCC_OUT_* (7 bits)
 * @set_use: OR of RKISP2_DPCC_SET_USE_* (4 bits)
 * @bpt_ctrl: OR of RKISP2_DPCC_BPT_*; other bits are dropped
 * @bpt_count: Number of valid @bp entries, at most RKISP2_DPCC_BPT_MAX
 * @set: Method sets 1 to 3
 * @pdaf_en: Non-zero enables the PDAF point correction (1 bit)
 * @pdaf_forward_med: PDAF forward-median mode (8 bits)
 * @pdaf_point_en: Bit n enables PDAF point n (16 bits)
 * @pdaf_offset_x: PDAF grid offset, x
 * @pdaf_offset_y: PDAF grid offset, y
 * @pdaf_wrap_x: PDAF grid period, x
 * @pdaf_wrap_y: PDAF grid period, y
 * @pdaf_wrap_x_num: PDAF grid repeat count, x
 * @pdaf_wrap_y_num: PDAF grid repeat count, y
 * @point: The 16 PDAF points, packed two per register
 * @bp: Bad-pixel table, @bpt_count entries
 */
struct rkisp2_params_dpcc {
	struct v4l2_isp_params_block_header header;
	__u8 instances;
	__u8 mode;
	__u8 output_mode;
	__u8 set_use;
	__u16 bpt_ctrl;
	__u16 bpt_count;
	struct rkisp2_params_dpcc_set set[3];
	__u8 pdaf_en;
	__u8 pdaf_forward_med;
	__u16 pdaf_point_en;
	__u16 pdaf_offset_x;
	__u16 pdaf_offset_y;
	__u16 pdaf_wrap_x;
	__u16 pdaf_wrap_y;
	__u16 pdaf_wrap_x_num;
	__u16 pdaf_wrap_y_num;
	struct rkisp2_params_dpcc_point point[RKISP2_DPCC_PDAF_POINTS];
	__u8 reserved[4];
	struct rkisp2_params_dpcc_bp bp[RKISP2_DPCC_BPT_MAX];
} __attribute__((aligned(8)));

#define RKISP2_GIC_SIGMA_Y_NUM		15

/**
 * struct rkisp2_params_gic - Green imbalance correction
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_GIC`.
 * Fields are vendor isp21_gic_cfg (what isp_gic_config() consumes). Bit
 * widths are those of the register fields. With
 * V4L2_ISP_PARAMS_FL_BLOCK_ENABLE the block is programmed and GIC_CONTROL
 * bit 0 is set. With V4L2_ISP_PARAMS_FL_BLOCK_DISABLE only that bit is
 * cleared. Without either flag nothing happens.
 *
 * @header: The RkISP2 parameters block header
 * @min_grad_thr_dark2: 10 bits
 * @min_grad_thr_dark1: 10 bits
 * @min_busy_thre: 10 bits
 * @dark_thre: 11 bits
 * @max_cor_v_both: 10 bits
 * @dark_thre_hi: 11 bits
 * @max_cor_v: 10 bits
 * @min_grad_thr2: 10 bits
 * @min_grad_thr1: 10 bits
 * @noise_base: 12 bits
 * @diff_clip: 16 bits, written as the whole NOISE_PARA2 register
 * @sigma_y: Sigma curve, 15 points of 16 bits
 * @kgrad2_dark: 4 bits
 * @kgrad1_dark: 4 bits
 * @strength_global_fix: 8 bits
 * @dark_thre_step: 4 bits
 * @kgrad2: 4 bits
 * @kgrad1: 4 bits
 * @gb_thre: 4 bits
 * @gr_ratio: 2 bits
 * @noise_scale: 7 bits
 */
struct rkisp2_params_gic {
	struct v4l2_isp_params_block_header header;
	__u16 min_grad_thr_dark2;
	__u16 min_grad_thr_dark1;
	__u16 min_busy_thre;
	__u16 dark_thre;
	__u16 max_cor_v_both;
	__u16 dark_thre_hi;
	__u16 max_cor_v;
	__u16 min_grad_thr2;
	__u16 min_grad_thr1;
	__u16 noise_base;
	__u16 diff_clip;
	__u16 sigma_y[RKISP2_GIC_SIGMA_Y_NUM];
	__u8 kgrad2_dark;
	__u8 kgrad1_dark;
	__u8 strength_global_fix;
	__u8 dark_thre_step;
	__u8 kgrad2;
	__u8 kgrad1;
	__u8 gb_thre;
	__u8 gr_ratio;
	__u8 noise_scale;
	__u8 reserved[3];
} __attribute__((aligned(8)));

/*
 * Phase 2 blocks (BAYNR, YNR, CNR, SHARP, DRC, DHAZ, 3D LUT). Each is
 * RKISP2_PARAMS_CONFIG_PRIO_PRE: vendor programs all of them in the same
 * pass, before the ISP starts. Inside one params buffer the blocks are
 * applied in buffer order, so send GAIN before CNR, DRC, dehaze and the
 * 3D LUT (they read or clear ISP3X_GAIN_CTRL bits).
 *
 * With V4L2_ISP_PARAMS_FL_BLOCK_ENABLE a block is programmed and its module
 * enable bit is set. With V4L2_ISP_PARAMS_FL_BLOCK_DISABLE only the enable
 * bit is cleared (and, for the gain consumers, their ISP3X_GAIN_CTRL bit,
 * as vendor does); the coefficients stay. Without either flag nothing is
 * written. Bit widths in the kernel-doc are those of the register fields.
 * Like vendor, the driver does not mask every field: a value wider than
 * its field loses its high bits in the hardware (checked on RK3588 by
 * reading the registers back), so keep each field within its width.
 */

#define RKISP2_BAYNR_XY_NUM		16

/**
 * struct rkisp2_params_baynr - Bayer 2D noise reduction (BAYNR)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_BAYNR`.
 * Fields are those vendor isp_baynr_config() writes (isp3x_baynr_cfg).
 *
 * @header: The RkISP2 parameters block header
 * @dat_max: Data maximum, 20 bits
 * @dgain: Digital gains 0, 1 and 2, 16 bits each
 * @pix_diff: Pixel difference threshold, 16 bits
 * @softthld: Soft threshold, 16 bits
 * @diff_thld: Difference threshold, 16 bits
 * @reg_w1: Weight 1, 16 bits
 * @bltflt_streng: Bilateral filter strength, 16 bits
 * @sigma_x: Noise curve x points, 16 bits each
 * @sigma_y: Noise curve y points, 16 bits each
 * @weit_d: Distance weights 0, 1 and 2, 10 bits each
 * @lg2_off: Log2 offset, 16 bits
 * @lg2_lgoff: Log2 log offset, 16 bits. On RK3588 LG_OFF and DAT_MAX read
 *	back as 0 whatever is written; rkaiq always writes 0x100, 0x8000 and
 *	0xfffff for ISP30. Written as vendor does.
 * @lg2_mode: Log2 mode, 2 bits
 * @gauss_en: Gauss filter enable, 1 bit
 * @log_bypass: Log transform bypass, 1 bit
 */
struct rkisp2_params_baynr {
	struct v4l2_isp_params_block_header header;
	__u32 dat_max;
	__u16 dgain[3];
	__u16 pix_diff;
	__u16 softthld;
	__u16 diff_thld;
	__u16 reg_w1;
	__u16 bltflt_streng;
	__u16 sigma_x[RKISP2_BAYNR_XY_NUM];
	__u16 sigma_y[RKISP2_BAYNR_XY_NUM];
	__u16 weit_d[3];
	__u16 lg2_off;
	__u16 lg2_lgoff;
	__u8 lg2_mode;
	__u8 gauss_en;
	__u8 log_bypass;
	__u8 reserved[7];
} __attribute__((aligned(8)));

#define RKISP2_YNR_XY_NUM		17

/**
 * struct rkisp2_params_ynr - Luma noise reduction (YNR)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_YNR`.
 * Fields are those vendor isp_ynr_config() writes (isp3x_ynr_cfg).
 *
 * @rnr_center_h and @rnr_center_v are the radial noise reduction center in
 * full-frame pixels. In dual-ISP (unite) mode the driver gives each core
 * its own x: the left core takes @rnr_center_h as is, the right core takes
 * it minus the column its input starts at (the cut between the cores less
 * the 128 overlap columns), clamped at 0. That is what rkaiq's splitter
 * computes for the frame center. Every other field is the same on both
 * cores.
 *
 * Enabling the module from the disabled state also sets the YNR
 * first-frame bit in ISP_CTRL1 (as vendor isp_ynr_enable() does); the
 * driver clears it again at the next frame end.
 *
 * @header: The RkISP2 parameters block header
 * @global_gain: Global gain, 10 bits
 * @rnr_max_r: Radial NR maximum radius, 16 bits
 * @local_gainscale: Local gain scale, 16 bits
 * @rnr_center_h: Radial NR center, x (full-frame pixels), 16 bits
 * @rnr_center_v: Radial NR center, y, 16 bits
 * @localgain_adj_thresh: Local gain adjust threshold, 16 bits
 * @localgain_adj: Local gain adjust, 16 bits
 * @low_bf_inv: Low-frequency bilateral filter inverse sigma 0 and 1, 16 bits
 * @low_thred_adj: Low-frequency threshold adjust, 16 bits
 * @low_peak_supress: Low-frequency peak suppression, 16 bits
 * @low_edge_adj_thresh: Low-frequency edge adjust threshold, 16 bits
 * @low_dist_adj: Low-frequency distance adjust, 16 bits
 * @low_center_weight: Low-frequency center weight, 16 bits
 * @high_thred_adj: High-frequency threshold adjust, 16 bits
 * @hi_min_adj: High-frequency minimum adjust, 16 bits
 * @lbf_weight_thres: Low bilateral filter weight threshold, 16 bits
 * @frame_full_size: Frame full size, 16 bits
 * @low_gauss1_coeff2: Gauss 1 coefficient 2, at most 10 bits (rkaiq: 0..256)
 * @low_gauss2_coeff2: Gauss 2 coefficient 2, at most 10 bits (rkaiq: 0..256)
 * @luma_points_x: Noise curve luma points, 16 bits each
 * @lsgm_y: Low-frequency sigma curve, 16 bits each
 * @hsgm_y: High-frequency sigma curve, 16 bits each
 * @rnr_en: Radial NR enable, 1 bit
 * @thumb_mix_cur_en: Thumbnail mix current frame enable, 1 bit
 * @global_gain_alpha: Global gain alpha, 4 bits
 * @flt1x1_bypass_sel: 1x1 filter bypass select, 2 bits
 * @sft5x5_bypass: 5x5 soft filter bypass, 1 bit
 * @flt1x1_bypass: 1x1 filter bypass, 1 bit
 * @lgft3x3_bypass: 3x3 low Gauss filter bypass, 1 bit
 * @lbft5x5_bypass: 5x5 low bilateral filter bypass, 1 bit
 * @bft3x3_bypass: 3x3 bilateral filter bypass, 1 bit
 * @low_bi_weight: Low-frequency bilateral weight, 8 bits
 * @low_weight: Low-frequency weight, 8 bits
 * @hi_edge_thed: High-frequency edge threshold, 8 bits
 * @high_retain_weight: High-frequency retain weight, 8 bits
 * @base_filter_weight: High-frequency base filter weights 0 to 2, 8 bits
 * @low_gauss1_coeff0: Gauss 1 coefficient 0, 8 bits
 * @low_gauss1_coeff1: Gauss 1 coefficient 1, 8 bits
 * @low_gauss2_coeff0: Gauss 2 coefficient 0, 8 bits
 * @low_gauss2_coeff1: Gauss 2 coefficient 1, 8 bits
 * @direction_weight: Direction weights 0 to 7, 8 bits
 * @rnr_strength: Radial NR strength curve, 8 bits each
 */
struct rkisp2_params_ynr {
	struct v4l2_isp_params_block_header header;
	__u16 global_gain;
	__u16 rnr_max_r;
	__u16 local_gainscale;
	__u16 rnr_center_h;
	__u16 rnr_center_v;
	__u16 localgain_adj_thresh;
	__u16 localgain_adj;
	__u16 low_bf_inv[2];
	__u16 low_thred_adj;
	__u16 low_peak_supress;
	__u16 low_edge_adj_thresh;
	__u16 low_dist_adj;
	__u16 low_center_weight;
	__u16 high_thred_adj;
	__u16 hi_min_adj;
	__u16 lbf_weight_thres;
	__u16 frame_full_size;
	__u16 low_gauss1_coeff2;
	__u16 low_gauss2_coeff2;
	__u16 luma_points_x[RKISP2_YNR_XY_NUM];
	__u16 lsgm_y[RKISP2_YNR_XY_NUM];
	__u16 hsgm_y[RKISP2_YNR_XY_NUM];
	__u8 rnr_en;
	__u8 thumb_mix_cur_en;
	__u8 global_gain_alpha;
	__u8 flt1x1_bypass_sel;
	__u8 sft5x5_bypass;
	__u8 flt1x1_bypass;
	__u8 lgft3x3_bypass;
	__u8 lbft5x5_bypass;
	__u8 bft3x3_bypass;
	__u8 low_bi_weight;
	__u8 low_weight;
	__u8 hi_edge_thed;
	__u8 high_retain_weight;
	__u8 base_filter_weight[3];
	__u8 low_gauss1_coeff0;
	__u8 low_gauss1_coeff1;
	__u8 low_gauss2_coeff0;
	__u8 low_gauss2_coeff1;
	__u8 direction_weight[8];
	__u8 rnr_strength[RKISP2_YNR_XY_NUM];
	__u8 reserved[5];
} __attribute__((aligned(8)));

#define RKISP2_CNR_SIGMA_Y_NUM		13

/**
 * struct rkisp2_params_cnr - Chroma noise reduction (CNR)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_CNR`.
 * Fields are those vendor isp_cnr_config() writes (isp3x_cnr_cfg).
 *
 * When ISP3X_GAIN_CTRL has no module enable (no GAIN block, a disabled
 * one, or one whose consumers the driver ignores), CNR runs on its global
 * gain: the driver sets the CNR exgain bypass bit and EXGAIN bit 15 and
 * drops @global_gain_alpha, as vendor does. The gain handler applies the
 * same rule when it turns gain off while CNR is on.
 *
 * Enabling the module from the disabled state also sets the CNR
 * first-frame bit in ISP_CTRL1, cleared again at the next frame end.
 *
 * @header: The RkISP2 parameters block header
 * @global_gain: Global gain, 10 bits
 * @hbf5_sigma: 5x5 high bilateral filter sigma, 16 bits
 * @lbf3_sigma: 3x3 low bilateral filter sigma, 13 bits (rkaiq: 0..8191)
 * @lbf5_weit_src: 5x5 low bilateral filter source weight, at most 10 bits
 *	(rkaiq: 0..128)
 * @thumb_mix_cur_en: Thumbnail mix current frame enable, 1 bit
 * @lq_bila_bypass: Low-quality bilateral bypass, 1 bit
 * @hq_bila_bypass: High-quality bilateral bypass, 1 bit
 * @exgain_bypass: External (GAIN block) gain bypass, 1 bit
 * @global_gain_alpha: Global gain alpha, 4 bits
 * @gain_1sigma: Gain 1 sigma, 8 bits
 * @gain_offset: Gain offset, 5 bits (rkaiq: 0..16)
 * @gain_iso: Gain ISO, 8 bits
 * @gain_uvgain: UV gains 0 and 1, 8 bits each
 * @lmed3_alpha: Low 3x3 median alpha, 8 bits
 * @lbf5_gain_c: 5x5 low bilateral filter chroma gain, 8 bits
 * @lbf5_gain_y: 5x5 low bilateral filter luma gain, 8 bits
 * @lbf5_weit_d: 5x5 low bilateral filter distance weights 0 to 4, 8 bits
 * @hmed3_alpha: High 3x3 median alpha, 8 bits
 * @hbf5_weit_src: 5x5 high bilateral filter source weight, 8 bits
 * @hbf5_min_wgt: 5x5 high bilateral filter minimum weight, 8 bits
 * @sigma_y: Sigma curve, 8 bits each
 */
struct rkisp2_params_cnr {
	struct v4l2_isp_params_block_header header;
	__u16 global_gain;
	__u16 hbf5_sigma;
	__u16 lbf3_sigma;
	__u16 lbf5_weit_src;
	__u8 thumb_mix_cur_en;
	__u8 lq_bila_bypass;
	__u8 hq_bila_bypass;
	__u8 exgain_bypass;
	__u8 global_gain_alpha;
	__u8 gain_1sigma;
	__u8 gain_offset;
	__u8 gain_iso;
	__u8 gain_uvgain[2];
	__u8 lmed3_alpha;
	__u8 lbf5_gain_c;
	__u8 lbf5_gain_y;
	__u8 lbf5_weit_d[5];
	__u8 hmed3_alpha;
	__u8 hbf5_weit_src;
	__u8 hbf5_min_wgt;
	__u8 sigma_y[RKISP2_CNR_SIGMA_Y_NUM];
	__u8 reserved[6];
} __attribute__((aligned(8)));

#define RKISP2_SHARP_X_NUM		7
#define RKISP2_SHARP_Y_NUM		8
#define RKISP2_SHARP_GAUS_COEF_NUM	6

/**
 * struct rkisp2_params_sharp - Sharpening (SHARP)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_SHARP`.
 * Fields are those vendor isp_sharp_config() writes (isp3x_sharp_cfg).
 * @sharp_ratio 0 makes the module pass the image through unsharpened.
 *
 * @header: The RkISP2 parameters block header
 * @pbf_sigma_inv: Pre bilateral filter inverse sigmas, 10 bits each
 * @bf_sigma_inv: Bilateral filter inverse sigmas, 10 bits each
 * @ehf_th: Edge high-frequency thresholds, 10 bits each
 * @clip_hf: High-frequency clip curve, 10 bits each
 * @bypass: Module bypass, 1 bit
 * @center_mode: Center mode, 1 bit
 * @exgain_bypass: External (GAIN block) gain bypass, 1 bit. SHARP_EN bit 3
 *	does not hold a 1 on RK3588 (ISP30 rkaiq always writes 0; ISP32 tunes it)
 * @pbf_ratio: Pre bilateral filter ratio, 8 bits
 * @gaus_ratio: Gauss filter ratio, 8 bits
 * @bf_ratio: Bilateral filter ratio, 8 bits
 * @sharp_ratio: Sharpening ratio, 7 bits (0..127)
 * @luma_dx: Luma curve x steps (log2), 4 bits each
 * @bf_sigma_shift: Bilateral filter sigma shift, 4 bits
 * @pbf_sigma_shift: Pre bilateral filter sigma shift, 4 bits
 * @pbf_coef: Pre bilateral filter coefficients 0 to 2, 8 bits
 * @bf_coef: Bilateral filter coefficients 0 to 2, 8 bits
 * @gaus_coef: Gauss filter coefficients 0 to 5, 8 bits
 */
struct rkisp2_params_sharp {
	struct v4l2_isp_params_block_header header;
	__u16 pbf_sigma_inv[RKISP2_SHARP_Y_NUM];
	__u16 bf_sigma_inv[RKISP2_SHARP_Y_NUM];
	__u16 ehf_th[RKISP2_SHARP_Y_NUM];
	__u16 clip_hf[RKISP2_SHARP_Y_NUM];
	__u8 bypass;
	__u8 center_mode;
	__u8 exgain_bypass;
	__u8 pbf_ratio;
	__u8 gaus_ratio;
	__u8 bf_ratio;
	__u8 sharp_ratio;
	__u8 luma_dx[RKISP2_SHARP_X_NUM];
	__u8 bf_sigma_shift;
	__u8 pbf_sigma_shift;
	__u8 pbf_coef[3];
	__u8 bf_coef[3];
	__u8 gaus_coef[RKISP2_SHARP_GAUS_COEF_NUM];
	__u8 reserved[4];
} __attribute__((aligned(8)));

#define RKISP2_DRC_Y_NUM		17

/**
 * struct rkisp2_params_drc - Dynamic range compression (DRC)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_DRC`.
 * Fields are those vendor isp_hdrdrc_config() writes (isp3x_drc_cfg).
 * Vendor's bypass_en and wr_cycle are not here: isp_hdrdrc_config() never
 * writes them.
 *
 * Register programming only. @weipre_frame (the previous-frame weight) and
 * @iir_weight are written as vendor does. The frame-to-frame state they
 * weigh lives inside the hardware: ISP30 DRC has no readback register
 * (vendor isp_stats_v3x.c never reads DRC, and every register from
 * DRC_CTRL0 to DRC_IIRWG_GAIN is configuration), so there is no DRC stats
 * block and userspace cannot close a loop on it. The first-frame bit set
 * on enable is the only temporal state the driver manages. Enabling from the disabled state sets
 * ISP3X_ADRC_FST_FRAME (cleared at the next frame end). Disable writes 0
 * to DRC_CTRL0 and clears RKISP2_GAIN_DRC in ISP3X_GAIN_CTRL, as vendor
 * isp_hdrdrc_enable() does.
 *
 * @header: The RkISP2 parameters block header
 * @compres_scl: Compression scale, 13 bits
 * @position: Position, 14 bits
 * @hpdetail_ratio: High-pass detail ratio, 12 bits
 * @lpdetail_ratio: Low-pass detail ratio, 12 bits
 * @force_sgm_inv0: Forced sigma inverse 0, 16 bits
 * @space_sgm_inv0: Space sigma inverse 0, 16 bits
 * @space_sgm_inv1: Space sigma inverse 1, 16 bits
 * @range_sgm_inv0: Range sigma inverse 0, 16 bits
 * @range_sgm_inv1: Range sigma inverse 1, 16 bits
 * @bilat_soft_thd: Bilateral soft threshold, 14 bits
 * @min_ogain: Minimum output gain, 16 bits
 * @iir_weight: Temporal IIR weight, 16 bits written
 * @gain_y: Gain curve, 16 bits each
 * @compres_y: Compression curve, 16 bits each
 * @scale_y: Scale curve, 16 bits each
 * @offset_pow2: Offset power of 2, 4 bits
 * @delta_scalein: Delta scale in, 8 bits
 * @bilat_wt_off: Bilateral weight offset, 8 bits
 * @weipre_frame: Previous-frame weight, 8 bits
 * @weicur_pix: Current pixel weight, 8 bits
 * @motion_scl: Motion scale, 8 bits
 * @edge_scl: Edge scale, 8 bits
 * @weig_bilat: Bilateral weight, 5 bits
 * @weig_maxl: Max luma weight, 5 bits
 * @enable_soft_thd: Bilateral soft threshold enable, 1 bit
 */
struct rkisp2_params_drc {
	struct v4l2_isp_params_block_header header;
	__u16 compres_scl;
	__u16 position;
	__u16 hpdetail_ratio;
	__u16 lpdetail_ratio;
	__u16 force_sgm_inv0;
	__u16 space_sgm_inv0;
	__u16 space_sgm_inv1;
	__u16 range_sgm_inv0;
	__u16 range_sgm_inv1;
	__u16 bilat_soft_thd;
	__u16 min_ogain;
	__u16 iir_weight;
	__u16 gain_y[RKISP2_DRC_Y_NUM];
	__u16 compres_y[RKISP2_DRC_Y_NUM];
	__u16 scale_y[RKISP2_DRC_Y_NUM];
	__u8 offset_pow2;
	__u8 delta_scalein;
	__u8 bilat_wt_off;
	__u8 weipre_frame;
	__u8 weicur_pix;
	__u8 motion_scl;
	__u8 edge_scl;
	__u8 weig_bilat;
	__u8 weig_maxl;
	__u8 enable_soft_thd;
} __attribute__((aligned(8)));

#define RKISP2_DHAZ_ENH_CURVE_NUM	17
#define RKISP2_DHAZ_SIGMA_IDX_NUM	15
#define RKISP2_DHAZ_SIGMA_LUT_NUM	17

/**
 * struct rkisp2_params_dhaz - Dehaze and enhancement (DHAZ)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_DHAZ`.
 * Fields are those vendor isp_dhaz_config() writes (isp3x_dhaz_cfg).
 *
 * Soft write-back (@soft_wr_en, phase 4): with it set, DHAZ_CTRL bit 25 is
 * set and the driver writes @adp_wt_wr, @adp_air_wr, @adp_tmax_wr,
 * @adp_gratio_wr (DHAZ_ADT_WR0/1) and @hist_wr (DHAZ_HIST_WR0..21, three
 * 10-bit samples per register), so the hardware takes its histogram IIR
 * and adaptive values from userspace instead of keeping its own. The
 * source of those values is the RKISP2_STATS_BLOCK_DHAZ stats block of an
 * earlier frame (h_rgb_iir[] and the adp_* read values); the driver keeps
 * no copy and writes exactly what the block carries. rkaiq turns this on
 * only in dual-ISP mode, where it feeds both cores the merged state (its
 * GetDehazeHistDuoISPSettingV30(); it ships the fixed ramp 16 * (i + 1)
 * rather than the measured values). With @soft_wr_en 0 nothing of this is
 * written, which is the phase 2 behaviour.
 *
 * Enabling the module from the disabled state sets DHAZ_CTRL's self force
 * update bit and ISP3X_DHAZ_FST_FRAME (cleared at the next frame end); in
 * unite mode every write of an enabled module sets the force update bit,
 * as vendor does. Disable clears the DHAZ_CTRL enable and RKISP2_GAIN_DHAZ
 * in ISP3X_GAIN_CTRL.
 *
 * @header: The RkISP2 parameters block header
 * @tmax_max: Transmission maximum, 16 bits
 * @tmax_off: Transmission offset, 16 bits
 * @hist_min: Histogram minimum, 9 bits
 * @hist_gratio: Histogram gain ratio, 16 bits
 * @hist_scale: Histogram scale, 16 bits
 * @enhance_value: Enhance value, 16 bits
 * @enhance_chroma: Enhance chroma, 16 bits
 * @iir_wt_sigma: IIR weight sigma, 11 bits
 * @iir_tmax_sigma: IIR transmission sigma, 11 bits
 * @cfg_wt: Fixed weight, 9 bits
 * @cfg_gratio: Fixed gain ratio, 16 bits
 * @cfg_tmax: Fixed transmission maximum, 16 bits
 * @range_sima: Bilateral filter range sigma, 9 bits
 * @dc_weitcur: Dark channel current weight, 16 bits
 * @bf_weight: Bilateral filter weight, 16 bits
 * @enh_curve: Enhance curve, 16 bits each
 * @sigma_lut: Gain sigma LUT, 16 bits each
 * @round_en: Rounding enable, 1 bit
 * @enhance_en: Enhance enable, 1 bit
 * @air_lc_en: Air light local enable, 1 bit
 * @hpara_en: Histogram parameter enable, 1 bit
 * @hist_en: Histogram enable, 1 bit
 * @dc_en: Dark channel enable, 1 bit
 * @yblk_th: Y block threshold, 8 bits
 * @yhist_th: Y histogram threshold, 8 bits
 * @dc_max_th: Dark channel maximum threshold, 8 bits
 * @dc_min_th: Dark channel minimum threshold, 8 bits
 * @wt_max: Weight maximum, 8 bits
 * @bright_max: Brightness maximum, 8 bits
 * @bright_min: Brightness minimum, 8 bits
 * @tmax_base: Transmission base, 8 bits
 * @dark_th: Dark threshold, 8 bits
 * @air_max: Air light maximum, 8 bits
 * @air_min: Air light minimum, 8 bits
 * @hist_k: Histogram k, 5 bits
 * @hist_th_off: Histogram threshold offset, 8 bits
 * @iir_sigma: IIR sigma, 8 bits
 * @stab_fnum: Stable frame count, 5 bits
 * @iir_air_sigma: IIR air light sigma, 8 bits
 * @iir_pre_wet: IIR previous-frame weight, 4 bits
 * @cfg_air: Fixed air light, 8 bits
 * @cfg_alpha: Fixed alpha, 8 bits
 * @space_sigma_pre: Previous-frame space sigma, 8 bits
 * @space_sigma_cur: Current-frame space sigma, 8 bits
 * @gaus_h: Gauss filter coefficients 0 to 2, 8 bits
 * @sigma_idx: Gain sigma index, 8 bits each
 * @soft_wr_en: Soft write-back enable, 1 bit (DHAZ_CTRL bit 25)
 * @adp_wt_wr: Written adaptive weight, 16 bits (soft write-back only)
 * @adp_air_wr: Written adaptive air light, 16 bits (soft write-back only)
 * @adp_tmax_wr: Written adaptive transmission maximum, 16 bits
 * @adp_gratio_wr: Written adaptive gain ratio, 16 bits
 * @hist_wr: Written histogram IIR, 10 bits each (soft write-back only)
 */
struct rkisp2_params_dhaz {
	struct v4l2_isp_params_block_header header;
	__u16 tmax_max;
	__u16 tmax_off;
	__u16 hist_min;
	__u16 hist_gratio;
	__u16 hist_scale;
	__u16 enhance_value;
	__u16 enhance_chroma;
	__u16 iir_wt_sigma;
	__u16 iir_tmax_sigma;
	__u16 cfg_wt;
	__u16 cfg_gratio;
	__u16 cfg_tmax;
	__u16 range_sima;
	__u16 dc_weitcur;
	__u16 bf_weight;
	__u16 enh_curve[RKISP2_DHAZ_ENH_CURVE_NUM];
	__u16 sigma_lut[RKISP2_DHAZ_SIGMA_LUT_NUM];
	__u8 round_en;
	__u8 enhance_en;
	__u8 air_lc_en;
	__u8 hpara_en;
	__u8 hist_en;
	__u8 dc_en;
	__u8 yblk_th;
	__u8 yhist_th;
	__u8 dc_max_th;
	__u8 dc_min_th;
	__u8 wt_max;
	__u8 bright_max;
	__u8 bright_min;
	__u8 tmax_base;
	__u8 dark_th;
	__u8 air_max;
	__u8 air_min;
	__u8 hist_k;
	__u8 hist_th_off;
	__u8 iir_sigma;
	__u8 stab_fnum;
	__u8 iir_air_sigma;
	__u8 iir_pre_wet;
	__u8 cfg_air;
	__u8 cfg_alpha;
	__u8 space_sigma_pre;
	__u8 space_sigma_cur;
	__u8 gaus_h[3];
	__u8 sigma_idx[RKISP2_DHAZ_SIGMA_IDX_NUM];
	__u8 soft_wr_en;
	__u16 adp_wt_wr;
	__u16 adp_air_wr;
	__u16 adp_tmax_wr;
	__u16 adp_gratio_wr;
	__u16 hist_wr[RKISP2_DHAZ_HIST_WR_NUM];
} __attribute__((aligned(8)));

/* 9 x 9 x 9 grid points */
#define RKISP2_3DLUT_GRID		9
#define RKISP2_3DLUT_SAMPLES		(RKISP2_3DLUT_GRID * RKISP2_3DLUT_GRID * \
					 RKISP2_3DLUT_GRID)

/**
 * struct rkisp2_params_3dlut_sample - Output color of one 3D LUT grid point
 *
 * @r: Red, 10 bits
 * @g: Green, 12 bits
 * @b: Blue, 10 bits
 */
struct rkisp2_params_3dlut_sample {
	__u16 r;
	__u16 g;
	__u16 b;
};

/**
 * struct rkisp2_params_3dlut - 3D color lookup table
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_3DLUT`.
 * The 729 samples are part of the block (no pointer, no file descriptor).
 * Grid point (r, g, b), each 0..8, is @lut[b * 81 + g * 9 + r]: red is the
 * fastest index, as in rkaiq's identity table. An identity cube has
 * r = (ri << 7) - (ri >> 3), g = (gi << 9) - (gi >> 3) and
 * b = (bi << 7) - (bi >> 3) at grid point (ri, gi, bi).
 *
 * ISP30 reads the table by DMA (vendor isp_3dlut_config()), so the driver
 * copies the samples into one of two driver-owned buffers, alternating, and
 * points MI_LUT_3D_RD_BASE at it. In unite mode both cores read the same
 * buffer. Enable sets the 3DLUT_CTRL enable and the update bit. Disable
 * clears both and RKISP2_GAIN_3DLUT in ISP3X_GAIN_CTRL, as vendor
 * isp_3dlut_enable() does.
 *
 * @header: The RkISP2 parameters block header
 * @lut: The table, RKISP2_3DLUT_SAMPLES entries
 */
struct rkisp2_params_3dlut {
	struct v4l2_isp_params_block_header header;
	struct rkisp2_params_3dlut_sample lut[RKISP2_3DLUT_SAMPLES];
	__u8 reserved[2];
} __attribute__((aligned(8)));

/*
 * Phase 3 blocks: measurement engines (full AWB, the three big AE windows
 * and the AF focus measure). Each is RKISP2_PARAMS_CONFIG_PRIO_PRE, like
 * vendor rkisp_params_first_cfg_v3x(), and each has a stats block of its
 * own that is present in the stats buffer only while a block of this kind
 * has its module enabled (so a stats buffer for a client that never sends
 * these blocks is unchanged). ENABLE programs the engine and sets its enable
 * bit, DISABLE clears only the enable bit, no flag writes nothing.
 *
 * Measurement windows are frame coordinates. In dual-ISP mode the driver
 * gives each core half of a window with rkisp2_unite_window() (half the
 * size, half the offset, the right core's offset moved by the 128-column
 * overlap), the same split the AE lite, histogram and reduced AWB blocks
 * use, and the stats are merged back into one frame-sized result.
 *
 * Field widths: where the kernel-doc gives a width it is the register
 * field the driver packs the value into, as vendor packs it. Vendor masks
 * only the single-bit flags and the 3-bit selects; a wider value loses its
 * high bits in the hardware.
 */

#define RKISP2_RAWAWB_YUV_LS_NUM	4
#define RKISP2_RAWAWB_WEICURVE_NUM	9
#define RKISP2_RAWAWB_WEIGHT_NUM	225

/**
 * struct rkisp2_rawawb_uv_region - one UV white-point detection region
 *
 * A quadrilateral in the UV plane (RAWAWB_UV_DETC_VERTEXn_i and
 * RAWAWB_UV_DETC_ISLOPEnm_i of region i).
 *
 * @vertex_u: U of vertices 0 to 3, 16 bits
 * @vertex_v: V of vertices 0 to 3, 16 bits
 * @islope: Inverse slopes of edges 0-1, 1-2, 2-3 and 3-0, written as
 *	    32-bit words
 */
struct rkisp2_rawawb_uv_region {
	__u16 vertex_u[4];
	__u16 vertex_v[4];
	__u32 islope[4];
};

/**
 * struct rkisp2_rawawb_yuv_ls - one light source of the 3D YUV detection
 *
 * Registers RAWAWB_YUV_X_COOR_{Y,U,V}_i, X1X2_DIS_i, INTERP_CURVE_UCOOR_i
 * and INTERP_CURVE_TH0..2_i of light source i.
 *
 * @coor_x1: Y, U and V of the reference point, 16 bits each
 * @vec_x21: Y, U and V of the reference vector, 16 bits each
 * @th: Interpolation curve thresholds 0 to 5, 16 bits each
 * @rotu: Interpolation curve U coordinates 0 to 5, 8 bits each
 * @dis_x1x2: Distance between the two reference points, 8 bits
 * @reserved: padding
 */
struct rkisp2_rawawb_yuv_ls {
	__u16 coor_x1[3];
	__u16 vec_x21[3];
	__u16 th[6];
	__u8 rotu[6];
	__u8 dis_x1x2;
	__u8 reserved;
};

/**
 * struct rkisp2_rawawb_xy_region - one XY white-point detection region
 *
 * Registers RAWAWB_XY_DETC_{NOR,BIG}_{X,Y}_i of region i: the normal and
 * the big rectangle in the XY plane.
 *
 * @nor_x: Normal rectangle X0 and X1, 16 bits each
 * @nor_y: Normal rectangle Y0 and Y1, 16 bits each
 * @big_x: Big rectangle X0 and X1, 16 bits each
 * @big_y: Big rectangle Y0 and Y1, 16 bits each
 */
struct rkisp2_rawawb_xy_region {
	__u16 nor_x[2];
	__u16 nor_y[2];
	__u16 big_x[2];
	__u16 big_y[2];
};

/**
 * struct rkisp2_rawawb_exc_region - one white-point exclusion region
 *
 * Registers RAWAWB_EXC_WP_REGIONi_XU and _YV, and region i's four bits in
 * RAWAWB_MULTIWINDOW_EXC_CTRL.
 *
 * @xu: X (or U) bounds 0 and 1, 16 bits each
 * @yv: Y (or V) bounds 0 and 1, 16 bits each
 * @excen: Exclude from the normal (0) and the big (1) region, 1 bit each
 * @measen: Measure this region (sum_*_exc stats), 1 bit, regions 0 to 3
 *	    only; ignored for regions 4 to 6, which have no such bit
 * @domain: 0 for the UV domain, 1 for XY, 1 bit
 */
struct rkisp2_rawawb_exc_region {
	__u16 xu[2];
	__u16 yv[2];
	__u8 excen[2];
	__u8 measen;
	__u8 domain;
};

/**
 * struct rkisp2_params_rawawb - full ISP30 auto white balance measurement
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_RAWAWB`. The registers vendor
 * isp_rawawb_config() writes (field list from isp3x_rawawb_meas_cfg, own
 * layout). Results are in RKISP2_STATS_BLOCK_RAWAWB (sums) and
 * RKISP2_STATS_BLOCK_AWB (the 15x15 block counts).
 *
 * This block programs the same AWB engine as RKISP2_PARAMS_BLOCK_AWB_MEAS,
 * which writes only the window, the limits and the block weights. Send one
 * of the two: whichever is applied last owns the engine (an enabled
 * AWB_MEAS block also stops the RAWAWB stats block).
 *
 * Disable clears RAWAWB_CTRL bit 0 and leaves the rest.
 *
 * @header: The RkISP2 parameters block header
 * @meas_window: Measurement window, frame coordinates (RAWAWB_WIN_OFFS,
 *		 RAWAWB_WIN_SIZE, 16 bits each). Split per core in unite mode.
 * @uv: The seven UV detection regions
 * @yuv_ls: The four light sources of the 3D YUV detection
 * @xy: The seven XY detection regions
 * @exc: The seven exclusion regions
 * @multiwindow: Four extra windows, offset and size in frame coordinates,
 *		 split per core in unite mode like @meas_window. The driver
 *		 programs RAWAWB_MULTIWINDOWn_OFFS with the offset and
 *		 RAWAWB_MULTIWINDOWn_SIZE with the end coordinate (offset +
 *		 size, 16 bits each), as rkaiq does for ISP30
 * @pre_wbgain_inv: Inverse of the white balance gains applied before the
 *		    engine, R, G and B, 16 bits each
 * @rgb2ryuv_mat: RGB to rotated YUV matrix, rows Y, U and V, columns R, G
 *		  and B, 16 bits each (RAWAWB_YUV_RGB2ROT{Y,U,V}_0/1)
 * @rgb2ryuv_ofs: Y, U and V offsets of that conversion, 16 bits each
 * @rgb2xy_wt: RGB to XY weights 0 to 2, 16 bits each
 * @rgb2xy_mat_x: RGB to XY matrix, X row, 16 bits each
 * @rgb2xy_mat_y: RGB to XY matrix, Y row, 16 bits each
 * @weicurve_y: Luma weight curve, Y coordinates of its nine points, 8 bits
 * @weicurve_w: Luma weight curve, weights of its nine points, 8 bits
 *		(the ninth is packed as 16 bits in YCOOR8, as vendor does)
 * @rawawb_sel: Tap the engine measures, VI_ISP_PATH RAWAWB_SEL, 2 bits
 * @uv_en: UV detection enable for the normal (0) and big (1) regions, 1 bit
 * @xy_en: XY detection enable, normal (0) and big (1), 1 bit
 * @yuv3d_en: 3D YUV detection enable, normal (0) and big (1), 1 bit
 * @yuv3d_ls_idx: Light source of each 3D YUV slot, 3 bits each
 * @wind_size: 0 for the 15x15 block grid, 1 for 8x8 (CTRL bit 18)
 * @lsc_bypass_en: Measure before lens shading, 1 bit (CTRL bit 19)
 * @light_num: Number of detection regions in use, 3 bits
 * @blk_measure_enable: Block (15x15 RAM) measurement enable, 1 bit
 * @blk_measure_mode: Block measurement mode, 1 bit
 * @blk_measure_xytype: Block measurement XY type, 1 bit
 * @blk_rtdw_measure_en: Block measurement of all pixels, 1 bit
 * @blk_measure_illu_idx: Detection region used by the block measurement,
 *			  3 bits
 * @blk_with_luma_wei_en: Apply the luma weight to the block measurement,
 *			  1 bit
 * @wp_luma_wei_en: Luma weighting of white points, normal (0) and big (1),
 *		    1 bit
 * @wp_blk_wei_en: Block weighting of white points, normal (0) and big (1),
 *		   1 bit
 * @wp_hist_xytype: Luma histogram XY type, 1 bit
 * @limits: Pixel limits for white-point detection, [0] min and [1] max,
 *	    8 bits each (RAWAWB_LIMIT_*)
 * @multiwindow_en: Multiwindow enable, MULTIWINDOW_EXC_CTRL bit 31
 * @weights: 15x15 block weights, 6 bits each, row-major. In unite mode each
 *	     core's half cells take the weight of their grid cell, as in
 *	     RKISP2_PARAMS_BLOCK_AWB_MEAS.
 * @reserved: padding
 */
struct rkisp2_params_rawawb {
	struct v4l2_isp_params_block_header header;
	struct rkisp2_isp_window meas_window;
	struct rkisp2_rawawb_uv_region uv[RKISP2_RAWAWB_REGION_NUM];
	struct rkisp2_rawawb_yuv_ls yuv_ls[RKISP2_RAWAWB_YUV_LS_NUM];
	struct rkisp2_rawawb_xy_region xy[RKISP2_RAWAWB_REGION_NUM];
	struct rkisp2_rawawb_exc_region exc[RKISP2_RAWAWB_REGION_NUM];
	struct rkisp2_isp_window multiwindow[RKISP2_RAWAWB_MULTIWINDOW_NUM];
	__u16 pre_wbgain_inv[3];
	__u16 rgb2ryuv_mat[3][3];
	__u16 rgb2ryuv_ofs[3];
	__u16 rgb2xy_wt[3];
	__u16 rgb2xy_mat_x[3];
	__u16 rgb2xy_mat_y[3];
	__u8 weicurve_y[RKISP2_RAWAWB_WEICURVE_NUM];
	__u8 weicurve_w[RKISP2_RAWAWB_WEICURVE_NUM];
	__u8 rawawb_sel;
	__u8 uv_en[2];
	__u8 xy_en[2];
	__u8 yuv3d_en[2];
	__u8 yuv3d_ls_idx[RKISP2_RAWAWB_YUV_LS_NUM];
	__u8 wind_size;
	__u8 lsc_bypass_en;
	__u8 light_num;
	__u8 blk_measure_enable;
	__u8 blk_measure_mode;
	__u8 blk_measure_xytype;
	__u8 blk_rtdw_measure_en;
	__u8 blk_measure_illu_idx;
	__u8 blk_with_luma_wei_en;
	__u8 wp_luma_wei_en[2];
	__u8 wp_blk_wei_en[2];
	__u8 wp_hist_xytype;
	struct rkisp2_isp_awb_color_quad limits[2];
	__u8 multiwindow_en;
	__u8 weights[RKISP2_RAWAWB_WEIGHT_NUM];
	__u8 reserved[7];
} __attribute__((aligned(8)));

/**
 * struct rkisp2_params_ae_big - one big auto exposure window
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_RAWAE1`,
 * :c:type:`RKISP2_PARAMS_BLOCK_RAWAE2` and
 * :c:type:`RKISP2_PARAMS_BLOCK_RAWAE3`. The registers vendor
 * isp_rawaebig_config() writes (field list from isp2x_rawaebig_meas_cfg).
 * Vendor's rawae1 is the RAWAE_BIG2 register block and measures on 3A
 * interrupt CH1, rawae2 is RAWAE_BIG3 on CH2, and rawae3 is RAWAE_BIG1 on
 * the 3A RAWAE_BIG interrupt. AE lite (RKISP2_PARAMS_BLOCK_AE_LITE) stays
 * window 0.
 * Results are in the stats block of the same name.
 *
 * The driver divides @meas_window by the grid size and programs the cell
 * size, shrinking it as vendor does so the grid stays inside the frame
 * (one column less when it would touch the right edge, one row less when
 * it would reach the last two lines, and an even number of rows).
 * Subwindows are programmed as start and end (offset + size) like vendor.
 *
 * @rawae_sel of rawae1 and rawae2 is VI_ISP_PATH RAWAE012_SEL, shared with
 * AE lite: the last block applied sets it for all three. rawae3 has its
 * own, RAWAE3_SEL.
 *
 * While a RKISP2_PARAMS_BLOCK_RAWAF block has @ae_mode on, RAWAE_BIG1 is
 * the AF engine's AE window and a RAWAE3 block is ignored, enable and
 * disable alike (vendor skips rawae3 while afaemode_en is set). Send RAWAF
 * before RAWAE3 in one buffer to get vendor's order.
 *
 * Disable clears RAWAE_BIG_CTRL bit 0 and leaves the rest.
 *
 * @header: The RkISP2 parameters block header
 * @rawae_sel: Tap the engine measures, 2 bits (VI_ISP_PATH)
 * @wnd_num: Grid: 0 for 1x1, 1 for 5x5, 2 or 3 for 15x15 (larger values are
 *	     taken as 3, as vendor does)
 * @subwin_en: Enable of each of the four subwindows
 * @meas_window: Grid window, frame coordinates, 16 bits each. Split per
 *		 core in unite mode.
 * @subwin: The four subwindows, frame coordinates, 16 bits each (offset +
 *	    size is written). Split per core in unite mode.
 * @reserved: padding
 */
struct rkisp2_params_ae_big {
	struct v4l2_isp_params_block_header header;
	__u8 rawae_sel;
	__u8 wnd_num;
	__u8 subwin_en[RKISP2_AE_BIG_SUBWIN_NUM];
	struct rkisp2_isp_window meas_window;
	struct rkisp2_isp_window subwin[RKISP2_AE_BIG_SUBWIN_NUM];
	__u8 reserved[2];
} __attribute__((aligned(8)));

#define RKISP2_AF_WIN_NUM		2
#define RKISP2_AF_GAMMA_NUM		17
#define RKISP2_AF_CURVE_NUM		2
#define RKISP2_AF_HIIR_COE_NUM		6
#define RKISP2_AF_V1IIR_COE_NUM		9
#define RKISP2_AF_V2IIR_COE_NUM		3
#define RKISP2_AF_VFIR_COE_NUM		3

/**
 * struct rkisp2_af_ldg_curve - AF luma-dependent gain curve
 *
 * One RAWAF_{H,V}_CURVE{L,H} register: @lumth | @gain << 8 | @gslp << 16.
 *
 * @lumth: Luma threshold, 8 bits
 * @gain: Gain, 8 bits
 * @gslp: Gain slope, 16 bits
 */
struct rkisp2_af_ldg_curve {
	__u8 lumth;
	__u8 gain;
	__u16 gslp;
};

/*
 * RAWAF block flag: read the 15x15 grid of this frame (struct
 * rkisp2_params_af). The first driver flag, V4L2_ISP_FL_DRIVER_FLAGS(0)
 * (V4L2_ISP_PARAMS_FL_DRIVER_FLAGS(0) before Linux 7.3), spelt out as the
 * macro has two names.
 */
#define RKISP2_PARAMS_FL_AF_GRID	(1U << 8)

/**
 * struct rkisp2_params_af - auto focus measure (RAWAF)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_RAWAF`. The registers vendor
 * isp_rawaf_config() writes (field list from isp3x_rawaf_meas_cfg, own
 * layout). This is the ISP focus measure; IMX708 PDAF data is a sensor
 * path and not this block. Results are in RKISP2_STATS_BLOCK_RAWAF.
 *
 * As vendor: AF is switched off while it is reprogrammed, window offsets
 * are raised to at least 2 (horizontal) and 1 (vertical), window A's size
 * is rounded down to a multiple of 15 (its 15x15 grid), @viir_en needs
 * @gaus_en and @v1_fir_sel needs @viir_en, and the horizontal IIR, vertical
 * IIR and luma-gain coefficients are written only when their enable is
 * set. vendor's line_num and line_en are not in the struct: vendor
 * isp_rawaf_config() never writes RAWAF_INT_LINE.
 *
 * With @ae_mode set, the driver also points RAWAE_BIG1 (vendor's rawae3) at
 * window A with a 15x15 grid and switches it with AF, as vendor
 * isp_rawaebig_config_foraf() does; RKISP2_PARAMS_BLOCK_RAWAE3 is ignored
 * until AF is disabled, and RKISP2_STATS_BLOCK_RAWAE3 carries that window's
 * results meanwhile.
 *
 * Disable clears RAWAF_CTRL bit 0 (and RAWAE_BIG1's in AE mode).
 *
 * RKISP2_PARAMS_FL_AF_GRID in @header.flags asks for the 15x15 grid of the
 * frame this params buffer applies to (struct rkisp2_stats_af @grid and
 * @cells); without it that frame's stats carry the window B sums only. The
 * flag may come with BLOCK_ENABLE (programmed, and the grid read), or alone,
 * with neither BLOCK_ENABLE nor BLOCK_DISABLE: then the block keeps its full
 * size, the payload is ignored and the engine is not touched. It asks for one
 * frame: a block without it, or no RAWAF block, reads no grid.
 *
 * @header: The RkISP2 parameters block header
 * @win: Windows A and B, frame coordinates (16 bits each; the register
 *	 holds V in the low half). Split per core in unite mode.
 * @gamma_y: Gamma curve, 17 points of 10 bits (0..1023, rkaiq's range;
 *	     a value of 1024 reads back as 0), written to RAWAF_GAMMA_Y0..8
 * @afm_thres: Focus value threshold, low 16 bits of RAWAF_THRES (the high
 *	       half keeps its value)
 * @h_fv_thresh: Horizontal focus value threshold, 16 bits
 * @v_fv_thresh: Vertical focus value threshold, 16 bits
 * @highlit_thresh: Highlight threshold, written as the whole register
 * @h1iir1_coe: First horizontal filter, first IIR stage
 * @h1iir2_coe: First horizontal filter, second IIR stage
 * @h2iir1_coe: Second horizontal filter, first IIR stage
 * @h2iir2_coe: Second horizontal filter, second IIR stage
 * @v1iir_coe: First vertical IIR filter
 * @v2iir_coe: Second vertical IIR filter
 * @v1fir_coe: First vertical FIR filter
 * @v2fir_coe: Second vertical FIR filter
 *
 * Every filter coefficient is a 12-bit two's complement value (-2047..2047,
 * rkaiq's range). The driver writes the s16 as is, like vendor; each
 * register half stores only bits 11:0, so -37 (0xffdb) reads back as 0xfdb.
 * @curve_h: Horizontal luma-dependent gain curves
 * @curve_v: Vertical luma-dependent gain curves
 * @rawaf_sel: Tap the engine measures, VI_ISP_PATH RAWAF_SEL, 2 bits
 * @num_afm_win: Number of windows programmed (1 or 2; more is taken as 2)
 * @gamma_en: Gamma enable, CTRL bit 1
 * @gaus_en: Gaussian prefilter enable, CTRL bit 2
 * @v1_fir_sel: First vertical filter is the FIR, CTRL bit 3
 * @hiir_en: Horizontal IIR enable, CTRL bit 4
 * @viir_en: Vertical IIR enable, CTRL bit 5
 * @accu_8bit_mode: 8-bit accumulation, CTRL bit 6
 * @ldg_en: Luma-dependent gain enable, CTRL bit 7
 * @h1_fv_mode: First horizontal focus value mode, CTRL bit 8
 * @h2_fv_mode: Second horizontal focus value mode, CTRL bit 9
 * @v1_fv_mode: First vertical focus value mode, CTRL bit 10
 * @v2_fv_mode: Second vertical focus value mode, CTRL bit 11
 * @ae_mode: AF-AE mode, CTRL bit 12 (see above)
 * @y_mode: Luma mode, CTRL bit 13
 * @afm_var_shift: Focus value shift of windows A and B, 3 bits each
 * @lum_var_shift: Luma shift of windows A and B, 3 bits each
 * @h1iir_var_shift: First horizontal filter shift, 3 bits
 * @h2iir_var_shift: Second horizontal filter shift, 3 bits
 * @v1iir_var_shift: First vertical filter shift, 3 bits
 * @v2iir_var_shift: Second vertical filter shift, 3 bits
 * @reserved: padding
 */
struct rkisp2_params_af {
	struct v4l2_isp_params_block_header header;
	struct rkisp2_isp_window win[RKISP2_AF_WIN_NUM];
	__u16 gamma_y[RKISP2_AF_GAMMA_NUM];
	__u16 afm_thres;
	__u16 h_fv_thresh;
	__u16 v_fv_thresh;
	__u16 highlit_thresh;
	__s16 h1iir1_coe[RKISP2_AF_HIIR_COE_NUM];
	__s16 h1iir2_coe[RKISP2_AF_HIIR_COE_NUM];
	__s16 h2iir1_coe[RKISP2_AF_HIIR_COE_NUM];
	__s16 h2iir2_coe[RKISP2_AF_HIIR_COE_NUM];
	__s16 v1iir_coe[RKISP2_AF_V1IIR_COE_NUM];
	__s16 v2iir_coe[RKISP2_AF_V2IIR_COE_NUM];
	__s16 v1fir_coe[RKISP2_AF_VFIR_COE_NUM];
	__s16 v2fir_coe[RKISP2_AF_VFIR_COE_NUM];
	struct rkisp2_af_ldg_curve curve_h[RKISP2_AF_CURVE_NUM];
	struct rkisp2_af_ldg_curve curve_v[RKISP2_AF_CURVE_NUM];
	__u8 rawaf_sel;
	__u8 num_afm_win;
	__u8 gamma_en;
	__u8 gaus_en;
	__u8 v1_fir_sel;
	__u8 hiir_en;
	__u8 viir_en;
	__u8 accu_8bit_mode;
	__u8 ldg_en;
	__u8 h1_fv_mode;
	__u8 h2_fv_mode;
	__u8 v1_fv_mode;
	__u8 v2_fv_mode;
	__u8 ae_mode;
	__u8 y_mode;
	__u8 afm_var_shift[RKISP2_AF_WIN_NUM];
	__u8 lum_var_shift[RKISP2_AF_WIN_NUM];
	__u8 h1iir_var_shift;
	__u8 h2iir_var_shift;
	__u8 v1iir_var_shift;
	__u8 v2iir_var_shift;
	__u8 reserved[3];
} __attribute__((aligned(8)));

/*
 * Mesh blocks. Both meshes are read by the ISP's own DMA
 * (MI_LUT_CAC_RD_*, MI_LUT_LDCH_RD_*). The block carries the mesh words
 * (no buffer fd, no pointer); on enable the driver copies the first
 * @mesh_len words into one of two driver-owned DMA buffers per core and
 * points the hardware at it, alternating, so a new mesh is never written
 * into the buffer the ISP is reading. v4l2-isp checks every block's size
 * against one fixed size, so @mesh is a fixed array at the cap below, not a
 * flexible array; only @mesh_len words are used.
 *
 * buf_prepare (QBUF) fails, and nothing reaches the hardware, when an
 * enabled block has @mesh_len 0, more than the cap, or not exactly the
 * length the ISP sink size gives (see each block). A block applied in a
 * stream whose sink size no longer gives that length (the format changed
 * after QBUF) is ignored with a warning. A block without the enable flag
 * does not need a mesh: DISABLE may be sent as the header alone.
 *
 * Copying the mesh happens in the frame-end interrupt (up to the cap: 75
 * KB for CAC, 258 KB for LDCH). Send the block when the mesh changes, not
 * with every frame: an absent block leaves the module and its mesh as they
 * are.
 */

/* 128-pixel PSF grid on a 4672 x 3504 frame: 37 x 28 points */
#define RKISP2_CAC_GRID_MAX		(37 * 28)
/* 9 words per PSF point, two channels (R, B) */
#define RKISP2_CAC_MESH_MAX		(RKISP2_CAC_GRID_MAX * 9 * 2)
#define RKISP2_CAC_STRENGTH_NUM		22

/**
 * struct rkisp2_params_cac - Chromatic aberration correction (CAC)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_CAC`.
 * Fields are those vendor isp_cac_config() writes (isp3x_cac_cfg), with the
 * PSF table in @mesh instead of a buffer fd. The driver derives vendor's
 * cfg_num, hsize and vsize from the ISP sink size: the PSF grid is one
 * point per 128 x 128 pixels (rkaiq's big-mode CAC scale; the handler
 * forces the ISP big mode on, as the big histogram blocks already do), so
 * for a sink of W x H
 *
 *	cols = (W + 126) / 128, rows = (H + 126) / 128
 *	@mesh_len = cols * rows * 9 * 2
 *
 * laid out as rkaiq writes it: the R plane, then the B plane, each rows
 * lines of cols * 9 words.
 *
 * Dual-ISP mode: each core gets cols_c = (core input width + 126) / 128
 * columns, the left core the first cols_c * 9 words of every line and the
 * right core the last (rkaiq CacAlgoAdaptor::Prepare). The right core's
 * @center_x is reduced by its input start / 4, clamped at 0 (rkaiq).
 *
 * Enable writes the parameters, the mesh base and sizes, then CAC_CTRL
 * with the enable and LUT enable bits (vendor's end state). Disable clears
 * those two bits and keeps @bypass_en and @center_en.
 *
 * @header: The RkISP2 parameters block header
 * @mesh_len: Mesh words used (see above)
 * @strength: Strength table, 11 bits each
 * @center_x: Optical center x (CAC_STRENGTH_CENTER low half, rkaiq units)
 * @center_y: Optical center y (high half)
 * @bypass_en: Bypass, 1 bit
 * @center_en: Use the optical center, 1 bit
 * @psf_sft_bit: PSF shift, 8 bits
 * @reserved: must be 0
 * @mesh: PSF table words
 */
struct rkisp2_params_cac {
	struct v4l2_isp_params_block_header header;
	__u32 mesh_len;
	__u16 strength[RKISP2_CAC_STRENGTH_NUM];
	__u16 center_x;
	__u16 center_y;
	__u8 bypass_en;
	__u8 center_en;
	__u8 psf_sft_bit;
	__u8 reserved;
	__u32 mesh[RKISP2_CAC_MESH_MAX];
} __attribute__((aligned(8)));

/* (4672 + 15) / 16 + 2 halved: 147 words a line; (3504 + 7) / 8 + 1 lines */
#define RKISP2_LDCH_MESH_MAX		(147 * 439 + 1)

/**
 * struct rkisp2_params_ldch - Horizontal lens distortion correction (LDCH)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_LDCH`.
 * Vendor isp_ldch_config() takes only a mesh (buffer fd, hsize, vsize) and
 * isp_ldch_enable() sets LDCH_STS bit 0. The driver derives hsize and
 * vsize from the ISP sink size as vendor's rkisp_init_mesh_buf() does:
 *
 *	hsize = ((W + 15) / 16 + 2) / 2 words, vsize = (H + 7) / 8 + 1 lines
 *	@mesh_len = hsize * vsize
 *
 * The words are rkaiq's mesh as written to its buffer (two 16-bit samples
 * per word).
 *
 * Single ISP only. In dual-ISP mode rkaiq generates a separate mesh per
 * core from that core's input rectangle with a closed generator, and the
 * mesh samples are source positions, so a column slice of a full-frame
 * mesh is not known to be valid for the right core. buf_prepare rejects an
 * enabled block in dual-ISP mode.
 *
 * LDCH and the ISP gain module are exclusive (vendor isp_gain_enable()
 * refuses gain while LDCH is on). An enable while ISP3X_GAIN_CTRL has the
 * module enable is ignored with a warning; send GAIN with BLOCK_DISABLE
 * first. Disable clears LDCH_STS bit 0 only.
 *
 * @header: The RkISP2 parameters block header
 * @mesh_len: Mesh words used (see above)
 * @reserved: must be 0
 * @mesh: Mesh words
 */
struct rkisp2_params_ldch {
	struct v4l2_isp_params_block_header header;
	__u32 mesh_len;
	__u32 reserved;
	__u32 mesh[RKISP2_LDCH_MESH_MAX];
} __attribute__((aligned(8)));

#define RKISP2_BAY3D_XY_NUM		16

/**
 * struct rkisp2_params_bay3d - Bayer 3D noise reduction (BAY3D)
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_BAY3D`.
 * Fields are those vendor isp_bay3d_config() writes (isp3x_bay3d_cfg).
 * Vendor's sig2_x is not here: isp_bay3d_config() never writes it. Widths
 * are rkaiq's clip ranges (rk_aiq_abayertnr_algo_bayertnr_v2.cpp); vendor
 * writes 16-bit halves unmasked, so a wider value reaches the register.
 *
 * The module keeps the previous frame in DMA buffers the driver owns: an
 * IIR and a current-frame buffer of ALIGN((w + w / 8) * h * 2, 16) bytes
 * and a downscaled buffer of 2 * ALIGN(w * h / 64, 16), per core, with w
 * and h the core's input size aligned to 16 (vendor
 * rkisp_alloc_internal_buf()). Every buffer is both the read and the write
 * base of its channel, with the MI auto-update bits set: the hardware
 * reads the previous frame and writes the new one in place, so the driver
 * swaps nothing at frame end (vendor isp_bay3d_enable() does the same).
 *
 * Dormant unless asked for: the buffers are allocated for the stream's ISP
 * sink by the first enabled BAY3D block, either at stream start (a params
 * buffer queued before it; the start fails with -ENOMEM if they cannot be
 * allocated) or at the QBUF of that block in a running stream (the QBUF
 * fails with -ENOMEM and nothing is armed). A sink whose buffers exceed
 * the bay3d_max_mib module parameter (default 16 MiB, i.e. up to
 * 2304x1296 on one core) is refused (-EINVAL at QBUF), as is an enabled
 * block in a stream with a non-Bayer input. The buffers stay until the
 * stream stops, also across a disable, so a later enable reuses them. A
 * block that slipped in while the stream started unarmed is ignored with
 * a warning. A disable is always accepted.
 *
 * Enabling from the disabled state programs the buffer bases and sizes per
 * core, sets ISP3X_RAW3D_FST_FRAME so the first frame does not read the
 * IIR buffer (cleared at the next frame end), and enables the module;
 * turning @bypass_en off on a running module also sets the first-frame
 * bit (vendor). Disable clears the enable and RKISP2_GAIN_BAY3D in
 * ISP3X_GAIN_CTRL. To reach the module through the gain path send GAIN
 * with RKISP2_GAIN_BAY3D in its consumers.
 *
 * @header: The RkISP2 parameters block header
 * @glbpk2: Global peak value, 28 bits
 * @softwgt: Soft weight, 10 bits
 * @hidif_th: High-frequency difference threshold, 16 bits
 * @wgtlmt: Weight limit, 10 bits
 * @wgtratio: Weight ratio, 10 bits
 * @sig0_x: Noise curve 0 x, 16 bits each
 * @sig0_y: Noise curve 0 y, 14 bits each
 * @sig1_x: Noise curve 1 x, 16 bits each
 * @sig1_y: Noise curve 1 y, 14 bits each
 * @sig2_y: Noise curve 2 y, 10 bits each
 * @bypass_en: Bypass the filter (module on), 1 bit
 * @hibypass_en: High-frequency bypass, 1 bit
 * @lobypass_en: Low-frequency bypass, 1 bit
 * @himed_bypass_en: High-frequency median bypass, 1 bit
 * @higaus_bypass_en: High-frequency Gauss bypass, 1 bit
 * @hiabs_possel: High-frequency absolute position select, 1 bit
 * @hichnsplit_en: High-frequency channel split, 1 bit
 * @lomed_bypass_en: Low-frequency median bypass, 1 bit
 * @logaus5_bypass_en: Low-frequency 5x5 Gauss bypass, 1 bit
 * @logaus3_bypass_en: Low-frequency 3x3 Gauss bypass, 1 bit
 * @glbpk_en: Global peak enable, 1 bit
 * @loswitch_protect: Low-frequency switch protect, 1 bit
 */
struct rkisp2_params_bay3d {
	struct v4l2_isp_params_block_header header;
	__u32 glbpk2;
	__u16 softwgt;
	__u16 hidif_th;
	__u16 wgtlmt;
	__u16 wgtratio;
	__u16 sig0_x[RKISP2_BAY3D_XY_NUM];
	__u16 sig0_y[RKISP2_BAY3D_XY_NUM];
	__u16 sig1_x[RKISP2_BAY3D_XY_NUM];
	__u16 sig1_y[RKISP2_BAY3D_XY_NUM];
	__u16 sig2_y[RKISP2_BAY3D_XY_NUM];
	__u8 bypass_en;
	__u8 hibypass_en;
	__u8 lobypass_en;
	__u8 himed_bypass_en;
	__u8 higaus_bypass_en;
	__u8 hiabs_possel;
	__u8 hichnsplit_en;
	__u8 lomed_bypass_en;
	__u8 logaus5_bypass_en;
	__u8 logaus3_bypass_en;
	__u8 glbpk_en;
	__u8 loswitch_protect;
} __attribute__((aligned(8)));

#define RKISP2_HDRMGE_CURVE_NUM		17

/**
 * struct rkisp2_params_hdrmge - HDR merge
 *
 * Identified by :c:type:`RKISP2_PARAMS_BLOCK_HDRMGE`.
 * Vendor isp_hdrmge_config() (isp_params_v3x.c:2565-2614). The coefficients
 * are always programmed, the module enable is not: the merge needs two
 * exposures at the ISP input, and the driver does not feed them yet (that is
 * rkcif plus the ISP input mux, not this block). Until it does, an enabled
 * block is accepted at QBUF, the coefficients are written, the module stays
 * disabled and the driver logs once per stream. A merge of a single exposure
 * would write a wrong image that looks like a successful enable.
 *
 * Vendor's isp_hdrmge_enable() does nothing on ISP30: the enable and the
 * exposure mode bits come from the CSI setup (csi.c SW_HDRMGE_EN and
 * SW_HDRMGE_MODE_FRAMEX2) and RKISP2_GAIN_HDRMGE of ISP3X_GAIN_CTRL follows
 * that enable (isp_gain_enable()). The driver sets both together once two
 * exposures are fed, and only then, never from the GAIN block. Disable
 * clears the module enable and that gain bit and leaves the coefficients.
 *
 * @header: The RkISP2 parameters block header
 * @gain0: Long exposure gain, 16 bits
 * @gain0_inv: Inverse of @gain0, 16 bits
 * @gain1: Middle exposure gain, 16 bits
 * @gain1_inv: Inverse of @gain1, 16 bits
 * @gain2: Short exposure gain, 8 bits
 * @s_base: Short frame is the base, 1 bit (HDRMGE_CTRL bit 1)
 * @ms_diff_0p8: Middle/short difference at 0.8, 8 bits (vendor ms_dif_0p8)
 * @ms_diff_0p15: Middle/short difference at 0.15, 8 bits
 * @lm_diff_0p9: Long/middle difference at 0.9, 8 bits (vendor lm_dif_0p9)
 * @lm_diff_0p15: Long/middle difference at 0.15, 8 bits (vendor lm_dif_0p15)
 * @ms_scl: Middle/short scale, 11 bits
 * @ms_thd0: Middle/short threshold 0, 10 bits
 * @ms_thd1: Middle/short threshold 1, 10 bits
 * @lm_scl: Long/middle scale, 11 bits
 * @lm_thd0: Long/middle threshold 0, 10 bits
 * @lm_thd1: Long/middle threshold 1, 10 bits
 * @curve_0: Difference curve 0, one 16 bit register field per entry
 * @curve_1: Difference curve 1, one 16 bit register field per entry
 * @e_y: Over exposure curve, one register per entry
 */
struct rkisp2_params_hdrmge {
	struct v4l2_isp_params_block_header header;
	__u16 gain0;
	__u16 gain0_inv;
	__u16 gain1;
	__u16 gain1_inv;
	__u8 gain2;
	__u8 s_base;
	__u8 ms_diff_0p8;
	__u8 ms_diff_0p15;
	__u8 lm_diff_0p9;
	__u8 lm_diff_0p15;
	__u16 ms_scl;
	__u16 ms_thd0;
	__u16 ms_thd1;
	__u16 lm_scl;
	__u16 lm_thd0;
	__u16 lm_thd1;
	__u16 curve_0[RKISP2_HDRMGE_CURVE_NUM];
	__u16 curve_1[RKISP2_HDRMGE_CURVE_NUM];
	__u16 e_y[RKISP2_HDRMGE_CURVE_NUM];
} __attribute__((aligned(8)));

#define RKISP2_PARAMS_MAX_SIZE					\
	(sizeof(struct rkisp2_params_bls)			+\
	sizeof(struct rkisp2_params_awb_gains)			+\
	sizeof(struct rkisp2_params_csm)			+\
	sizeof(struct rkisp2_params_ccm)			+\
	sizeof(struct rkisp2_params_goc)			+\
	sizeof(struct rkisp2_params_lsc)			+\
	sizeof(struct rkisp2_params_crop)			+\
	sizeof(struct rkisp2_params_ae_lite)			+\
	sizeof(struct rkisp2_params_hist_lite)			+\
	sizeof(struct rkisp2_params_hist_big) * 3		+\
	sizeof(struct rkisp2_params_awb_meas)			+\
	sizeof(struct rkisp2_params_debayer)			+\
	sizeof(struct rkisp2_params_sdg)			+\
	sizeof(struct rkisp2_params_cproc)			+\
	sizeof(struct rkisp2_params_ie)				+\
	sizeof(struct rkisp2_params_cgc)			+\
	sizeof(struct rkisp2_params_gain)			+\
	sizeof(struct rkisp2_params_dpcc)			+\
	sizeof(struct rkisp2_params_gic)			+\
	sizeof(struct rkisp2_params_baynr)			+\
	sizeof(struct rkisp2_params_ynr)			+\
	sizeof(struct rkisp2_params_cnr)			+\
	sizeof(struct rkisp2_params_sharp)			+\
	sizeof(struct rkisp2_params_drc)			+\
	sizeof(struct rkisp2_params_dhaz)			+\
	sizeof(struct rkisp2_params_3dlut)			+\
	sizeof(struct rkisp2_params_rawawb)			+\
	sizeof(struct rkisp2_params_ae_big) * 3		+\
	sizeof(struct rkisp2_params_af)				+\
	sizeof(struct rkisp2_params_cac)			+\
	sizeof(struct rkisp2_params_ldch)			+\
	sizeof(struct rkisp2_params_bay3d)			+\
	sizeof(struct rkisp2_params_hdrmge))

/*
 * Read-only capability controls on the ISP subdevice (rkisp2_isp)
 *
 * Both are fixed for the life of the device and can be read with
 * VIDIOC_G_EXT_CTRLS (or VIDIOC_QUERY_EXT_CTRL, whose default is the value) on
 * the ISP's v4l-subdev node before any format is set or stream started. A
 * kernel without them returns -EINVAL for the IDs: userspace then assumes one
 * core and reads the 3DNR cap from the module parameter, if at all.
 *
 * The IDs are not reserved in linux/v4l2-controls.h. Control IDs are per
 * device, and the ISP subdevice has no other controls, so the base only has
 * to stay inside the user class.
 */
#define RKISP2_CID_BASE			(V4L2_CID_USER_BASE + 0x1f00)

/*
 * RKISP2_CID_ISP_CORES: the number of ISP cores this device drives, 1 or 2.
 *
 * 2 means dual-ISP ("unite") mode (DT compatible "rockchip,rk3588-isp-unite"):
 * one media device and one rkisp2_isp entity drive both RK3588 ISP cores, and
 * every frame is cut in two columns (the second core does not appear in the
 * media graph). In that mode:
 *
 * - The pixel throughput is twice that of one core.
 * - The main path output must be the sink size (no scaling, no horizontal
 *   crop).
 * - LDCH blocks are rejected.
 * - Measurement windows, grids and the YNR radial center are given in full
 *   frame coordinates; the driver splits them per core and merges the stats.
 * - Bayer 3DNR needs one set of buffers per core (see below).
 *
 * Core c takes in core_w(c) columns of a sink that is w wide:
 *
 *	split     = ALIGN(w / 2, 16)
 *	core_w(0) = split + 128
 *	core_w(1) = w - split + 128
 *
 * and core_w(0) = w with one core.
 */
#define RKISP2_CID_ISP_CORES		(RKISP2_CID_BASE + 0x01)

/*
 * RKISP2_CID_BAY3D_MAX_MIB: the Bayer 3DNR memory cap in MiB (the
 * bay3d_max_mib module parameter, set at load time).
 *
 * The first enabled RKISP2_PARAMS_BLOCK_BAY3D block of a stream allocates,
 * for a w x h sink and n = RKISP2_CID_ISP_CORES cores (all cores get the
 * sizes of core 0):
 *
 *	cw    = ALIGN(core_w(0), 16)
 *	ch    = ALIGN(h, 16)
 *	iir   = ALIGN((cw + cw / 8) * ch * 2, 16)
 *	ds    = 2 * ALIGN(cw * ch / 64, 16)
 *	total = n * (2 * iir + ds) bytes
 *
 * If total > (cap << 20) the block is rejected at VIDIOC_QBUF with -EINVAL
 * (or ignored, with a warning, when it was queued before stream start).
 * Userspace that queues params while streaming should leave 3DNR off when
 * total is over the cap, or every params buffer carrying it fails.
 */
#define RKISP2_CID_BAY3D_MAX_MIB	(RKISP2_CID_BASE + 0x02)

#endif /* _UAPI_RKISP2_CONFIG_H */
