// SPDX-License-Identifier: (GPL-2.0-or-later OR MIT)
/*
 * Rockchip ISP2 Driver - Params subdevice
 *
 * Copyright (C) 2017 Rockchip Electronics Co., Ltd.
 * Copyright (C) 2026 Ideas on Board Oy.
 */

#include <linux/bitfield.h>
#include <linux/build_bug.h>
#include <linux/delay.h>
#include <linux/moduleparam.h>
#include <linux/dma-mapping.h>
#include <linux/math.h>
#include <linux/string.h>

#include <media/v4l2-common.h>
#include <media/v4l2-event.h>
#include <media/v4l2-ioctl.h>
#include <media/v4l2-isp.h>
#include <media/v4l2-rect.h>
#include <media/videobuf2-core.h>
#include <media/videobuf2-vmalloc.h>

#include "rkisp2-common.h"

#define RKISP2_PARAMS_DEV_NAME	RKISP2_DRIVER_NAME "_params"

#define RKISP2_PARAMS_BLOCK_INFO(block, data) \
	[RKISP2_PARAMS_BLOCK_ ## block] = { \
		.size = sizeof(struct rkisp2_params_ ## data), \
	}

#define RKISP2_PARAMS_BLOCK_HANDLER_INFO(block, handler_postfix, prio_postfix) \
	[RKISP2_PARAMS_BLOCK_ ## block] = { \
		.handler = rkisp2_params_ ## handler_postfix,\
		.priority = RKISP2_PARAMS_CONFIG_PRIO_ ## prio_postfix, \
	}

/*
 * We only need one instance of hist_big here since it's only for accessing the
 * members of the union
 */
union rkisp2_params_block {
	const struct v4l2_isp_params_block_header *header;
	const struct rkisp2_params_bls *bls;
	const struct rkisp2_params_awb_gains *awb_gains;
	const struct rkisp2_params_csm *csm;
	const struct rkisp2_params_ccm *ccm;
	const struct rkisp2_params_goc *goc;
	const struct rkisp2_params_lsc *lsc;
	const struct rkisp2_params_crop *crop;
	const struct rkisp2_params_ae_lite *ae_lite;
	const struct rkisp2_params_hist_lite *hist_lite;
	const struct rkisp2_params_hist_big *hist_big;
	const struct rkisp2_params_awb_meas *awb_meas;
	const struct rkisp2_params_debayer *debayer;
	const struct rkisp2_params_sdg *sdg;
	const struct rkisp2_params_cproc *cproc;
	const struct rkisp2_params_ie *ie;
	const struct rkisp2_params_cgc *cgc;
	const struct rkisp2_params_gain *gain;
	const struct rkisp2_params_dpcc *dpcc;
	const struct rkisp2_params_gic *gic;
	const struct rkisp2_params_baynr *baynr;
	const struct rkisp2_params_ynr *ynr;
	const struct rkisp2_params_cnr *cnr;
	const struct rkisp2_params_sharp *sharp;
	const struct rkisp2_params_drc *drc;
	const struct rkisp2_params_dhaz *dhaz;
	const struct rkisp2_params_3dlut *lut3d;
	const struct rkisp2_params_rawawb *rawawb;
	const struct rkisp2_params_ae_big *ae_big;
	const struct rkisp2_params_af *af;
	const struct rkisp2_params_cac *cac;
	const struct rkisp2_params_ldch *ldch;
	const struct rkisp2_params_bay3d *bay3d;
	const struct rkisp2_params_hdrmge *hdrmge;
	const __u8 *data;
};

static void rkisp2_params_bls(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_awb_gains(struct rkisp2_params *params,
				    union rkisp2_params_block block);
static void rkisp2_params_csm(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_ccm(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_goc(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_lsc(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_crop(struct rkisp2_params *params,
			       union rkisp2_params_block block);
static void rkisp2_params_ae_lite(struct rkisp2_params *params,
				  union rkisp2_params_block block);
static void rkisp2_params_hist_lite(struct rkisp2_params *params,
				    union rkisp2_params_block block);
static void rkisp2_params_hist_big(struct rkisp2_params *params,
				   union rkisp2_params_block block);
static void rkisp2_params_awb_meas(struct rkisp2_params *params,
				   union rkisp2_params_block block);
static void rkisp2_params_debayer(struct rkisp2_params *params,
				  union rkisp2_params_block block);
static void rkisp2_params_sdg(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_cproc(struct rkisp2_params *params,
				union rkisp2_params_block block);
static void rkisp2_params_ie(struct rkisp2_params *params,
			     union rkisp2_params_block block);
static void rkisp2_params_cgc(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_gain(struct rkisp2_params *params,
			       union rkisp2_params_block block);
static void rkisp2_params_dpcc(struct rkisp2_params *params,
			       union rkisp2_params_block block);
static void rkisp2_params_gic(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_baynr(struct rkisp2_params *params,
				union rkisp2_params_block block);
static void rkisp2_params_ynr(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_cnr(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_sharp(struct rkisp2_params *params,
				union rkisp2_params_block block);
static void rkisp2_params_drc(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_dhaz(struct rkisp2_params *params,
			       union rkisp2_params_block block);
static void rkisp2_params_3dlut(struct rkisp2_params *params,
				union rkisp2_params_block block);
static void rkisp2_params_rawawb(struct rkisp2_params *params,
				 union rkisp2_params_block block);
static void rkisp2_params_ae_big(struct rkisp2_params *params,
				 union rkisp2_params_block block);
static void rkisp2_params_af(struct rkisp2_params *params,
			     union rkisp2_params_block block);
static void rkisp2_params_cac(struct rkisp2_params *params,
			      union rkisp2_params_block block);
static void rkisp2_params_ldch(struct rkisp2_params *params,
			       union rkisp2_params_block block);
static void rkisp2_params_bay3d(struct rkisp2_params *params,
				union rkisp2_params_block block);
static void rkisp2_params_hdrmge(struct rkisp2_params *params,
				 union rkisp2_params_block block);

typedef void (*rkisp2_params_handler)(struct rkisp2_params *params,
				      const union rkisp2_params_block block);

enum rkisp2_params_configure_priority {
	RKISP2_PARAMS_CONFIG_PRIO_NONE = 0,
	RKISP2_PARAMS_CONFIG_PRIO_PRE,
	RKISP2_PARAMS_CONFIG_PRIO_POST,
};

struct rkisp2_params_block_handler_info {
	rkisp2_params_handler handler;
	enum rkisp2_params_configure_priority priority;
};

static const struct rkisp2_params_block_handler_info
rkisp2_params_handlers[] = {
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(BLS, bls, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(AWB_GAINS, awb_gains, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(CSM, csm, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(CCM, ccm, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(GOC, goc, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(LSC, lsc, POST),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(CROP, crop, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(AE_LITE, ae_lite, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(HIST_LITE, hist_lite, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(HIST_BIG0, hist_big, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(HIST_BIG1, hist_big, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(HIST_BIG2, hist_big, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(AWB_MEAS, awb_meas, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(DEBAYER, debayer, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(SDG, sdg, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(CPROC, cproc, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(IE, ie, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(CGC, cgc, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(GAIN, gain, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(DPCC, dpcc, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(GIC, gic, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(BAYNR, baynr, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(YNR, ynr, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(CNR, cnr, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(SHARP, sharp, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(DRC, drc, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(DHAZ, dhaz, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(3DLUT, 3dlut, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(RAWAWB, rawawb, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(RAWAE1, ae_big, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(RAWAE2, ae_big, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(RAWAE3, ae_big, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(RAWAF, af, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(CAC, cac, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(LDCH, ldch, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(BAY3D, bay3d, PRE),
	RKISP2_PARAMS_BLOCK_HANDLER_INFO(HDRMGE, hdrmge, PRE),
};

static const struct v4l2_isp_params_block_type_info
rkisp2_params_block_types_info[] = {
	RKISP2_PARAMS_BLOCK_INFO(BLS, bls),
	RKISP2_PARAMS_BLOCK_INFO(AWB_GAINS, awb_gains),
	RKISP2_PARAMS_BLOCK_INFO(CSM, csm),
	RKISP2_PARAMS_BLOCK_INFO(CCM, ccm),
	RKISP2_PARAMS_BLOCK_INFO(GOC, goc),
	RKISP2_PARAMS_BLOCK_INFO(LSC, lsc),
	RKISP2_PARAMS_BLOCK_INFO(CROP, crop),
	RKISP2_PARAMS_BLOCK_INFO(AE_LITE, ae_lite),
	RKISP2_PARAMS_BLOCK_INFO(HIST_LITE, hist_lite),
	RKISP2_PARAMS_BLOCK_INFO(HIST_BIG0, hist_big),
	RKISP2_PARAMS_BLOCK_INFO(HIST_BIG1, hist_big),
	RKISP2_PARAMS_BLOCK_INFO(HIST_BIG2, hist_big),
	RKISP2_PARAMS_BLOCK_INFO(AWB_MEAS, awb_meas),
	RKISP2_PARAMS_BLOCK_INFO(DEBAYER, debayer),
	RKISP2_PARAMS_BLOCK_INFO(SDG, sdg),
	RKISP2_PARAMS_BLOCK_INFO(CPROC, cproc),
	RKISP2_PARAMS_BLOCK_INFO(IE, ie),
	RKISP2_PARAMS_BLOCK_INFO(CGC, cgc),
	RKISP2_PARAMS_BLOCK_INFO(GAIN, gain),
	RKISP2_PARAMS_BLOCK_INFO(DPCC, dpcc),
	RKISP2_PARAMS_BLOCK_INFO(GIC, gic),
	RKISP2_PARAMS_BLOCK_INFO(BAYNR, baynr),
	RKISP2_PARAMS_BLOCK_INFO(YNR, ynr),
	RKISP2_PARAMS_BLOCK_INFO(CNR, cnr),
	RKISP2_PARAMS_BLOCK_INFO(SHARP, sharp),
	RKISP2_PARAMS_BLOCK_INFO(DRC, drc),
	RKISP2_PARAMS_BLOCK_INFO(DHAZ, dhaz),
	RKISP2_PARAMS_BLOCK_INFO(3DLUT, 3dlut),
	RKISP2_PARAMS_BLOCK_INFO(RAWAWB, rawawb),
	RKISP2_PARAMS_BLOCK_INFO(RAWAE1, ae_big),
	RKISP2_PARAMS_BLOCK_INFO(RAWAE2, ae_big),
	RKISP2_PARAMS_BLOCK_INFO(RAWAE3, ae_big),
	RKISP2_PARAMS_BLOCK_INFO(RAWAF, af),
	RKISP2_PARAMS_BLOCK_INFO(CAC, cac),
	RKISP2_PARAMS_BLOCK_INFO(LDCH, ldch),
	RKISP2_PARAMS_BLOCK_INFO(BAY3D, bay3d),
	RKISP2_PARAMS_BLOCK_INFO(HDRMGE, hdrmge),
};

static_assert(ARRAY_SIZE(rkisp2_params_handlers) ==
	      ARRAY_SIZE(rkisp2_params_block_types_info));

/* The uAPI spells out the first driver flag; the macro has two names. */
#ifdef V4L2_ISP_FL_DRIVER_FLAGS
static_assert(RKISP2_PARAMS_FL_AF_GRID == BIT(V4L2_ISP_FL_DRIVER_FLAGS(0)));
#else
static_assert(RKISP2_PARAMS_FL_AF_GRID ==
	      BIT(V4L2_ISP_PARAMS_FL_DRIVER_FLAGS(0)));
#endif

/* Blocks stay a multiple of 8 bytes (v4l2-isp block size rule). */
static_assert(sizeof(struct rkisp2_params_dpcc) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_gic) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_baynr) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_ynr) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_cnr) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_sharp) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_drc) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_dhaz) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_3dlut) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_rawawb) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_ae_big) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_af) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_cac) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_ldch) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_bay3d) % 8 == 0);
static_assert(sizeof(struct rkisp2_params_hdrmge) % 8 == 0);
/* The HDRMGE curve registers follow each other: 17 DIFF_Y, 17 OVER_Y. */
static_assert(ISP3X_HDRMGE_DIFF_Y16 - ISP3X_HDRMGE_DIFF_Y0 ==
	      (RKISP2_HDRMGE_CURVE_NUM - 1) * 4);
static_assert(ISP3X_HDRMGE_OVER_Y16 - ISP3X_HDRMGE_OVER_Y0 ==
	      (RKISP2_HDRMGE_CURVE_NUM - 1) * 4);
/* The 11 CAC strength registers follow each other. */
static_assert(ISP3X_CAC_STRENGTH10 - ISP3X_CAC_STRENGTH0 == 10 * 4);
/* One 32-bit DMA word per 3D LUT sample. */
static_assert(RKISP2_PARAMS_LUT3D_SIZE == RKISP2_3DLUT_SAMPLES * 4);
/* The DPCC instances are 0x100 apart and have identical layouts. */
static_assert(ISP3X_DPCC1_BASE - ISP3X_DPCC0_BASE == 0x100);
static_assert(ISP3X_DPCC2_BASE - ISP3X_DPCC1_BASE == 0x100);
/* The repeated RAWAWB register groups the handler writes in loops. */
static_assert(ISP3X_RAWAWB_UV_DETC_VERTEX0_6 - ISP3X_RAWAWB_UV_DETC_VERTEX0_0 ==
	      6 * 0x20);
static_assert(ISP3X_RAWAWB_UV_DETC_ISLOPE30_6 - ISP3X_RAWAWB_UV_DETC_VERTEX0_6 ==
	      0x1c);
static_assert(ISP3X_RAWAWB_UV_DETC_ISLOPE10_5 - ISP3X_RAWAWB_UV_DETC_VERTEX0_5 ==
	      0x14);
static_assert(ISP3X_RAWAWB_YUV_X_COOR_Y_3 - ISP3X_RAWAWB_YUV_X_COOR_Y_0 ==
	      3 * 0x20);
static_assert(ISP3X_RAWAWB_YUV_INTERP_CURVE_TH2_3 -
	      ISP3X_RAWAWB_YUV_X_COOR_Y_3 == 0x1c);
static_assert(ISP3X_RAWAWB_XY_DETC_NOR_X_6 - ISP3X_RAWAWB_XY_DETC_NOR_X_0 ==
	      6 * 0x18);
static_assert(ISP3X_RAWAWB_XY_DETC_BIG_Y_6 - ISP3X_RAWAWB_XY_DETC_NOR_X_6 ==
	      0xc);
static_assert(ISP3X_RAWAWB_MULTIWINDOW3_SIZE - ISP3X_RAWAWB_MULTIWINDOW0_OFFS ==
	      3 * 8 + 4);
static_assert(ISP3X_RAWAWB_EXC_WP_REGION6_YV - ISP3X_RAWAWB_EXC_WP_REGION0_XU ==
	      6 * 8 + 4);

/* The image-effect uAPI numbers are V4L2_COLORFX_* (7.3 v4l2-controls.h). */
static_assert(RKISP2_IE_EFFECT_BW == V4L2_COLORFX_BW);
static_assert(RKISP2_IE_EFFECT_SEPIA == V4L2_COLORFX_SEPIA);
static_assert(RKISP2_IE_EFFECT_NEGATIVE == V4L2_COLORFX_NEGATIVE);
static_assert(RKISP2_IE_EFFECT_EMBOSS == V4L2_COLORFX_EMBOSS);
static_assert(RKISP2_IE_EFFECT_SKETCH == V4L2_COLORFX_SKETCH);
static_assert(RKISP2_IE_EFFECT_AQUA == V4L2_COLORFX_AQUA);
static_assert(RKISP2_IE_EFFECT_SET_CBCR == V4L2_COLORFX_SET_CBCR);

/*
 * Gain consumers the gain handler passes through to ISP3X_GAIN_CTRL. A bit
 * joins this mask in the commit that adds (or wires) its module: LSC with
 * CNR (the first block whose result depends on the gain enable), then DRC,
 * dehaze and 3D LUT, then Bayer 3DNR with its DMA buffers (phase 4). HDR
 * merge never joins: RKISP2_GAIN_HDRMGE is set by rkisp2_params_hdrmge()
 * itself, only while it runs a merge of two exposures, and the gain handler
 * keeps it while that runs. Each
 * consumer's disable path clears its own bit, as vendor isp_*_enable() do.
 *
 * LDCH has no GAIN_CTRL bit. Vendor keeps gain and LDCH exclusive: gain
 * refuses to enable while LDCH is on (checked in rkisp2_params_gain()), and
 * rkisp2_params_ldch() refuses to enable while ISP3X_GAIN_CTRL has
 * ISP3X_MODULE_EN set.
 */
/*
 * Hardware bits of CAC_CTRL and LDCH_STS that are never written back:
 * bit 31 (vendor ISP3X_SELF_FORCE_UPD / ISP3X_LDCH_FORCE_UPD, which vendor's
 * CAC enable clears) and LDCH's map error flag.
 */
#define RKISP2_CAC_CTRL_FORCE_UPD	BIT(31)
#define RKISP2_LDCH_STS_STATUS		(ISP3X_LDCH_MAP_ERR | ISP3X_LDCH_FORCE_UPD)
/* Time LDCH gets to pre-read its mesh after a forced update (vendor: 50 us) */
#define RKISP2_LDCH_PREREAD_US		50

/*
 * LDCH experiment flags (module parameter ldch_mode, rkisp2_ldch_mode_flags()).
 * GUARD: around every forced shadow update while LDCH is on, set LDCH_STS
 * bit 0, wait RKISP2_LDCH_PREREAD_US, clear it (8ae1c5e, vendor rkisp.c:929-941).
 */
#define RKISP2_LDCH_F_GUARD		BIT(0)
/*
 * LATCH_CHANGE: no forced update for a params application that programs,
 * enables or disables LDCH. LATCH_ON: none while LDCH was already on. The
 * writes then take effect at the frame boundary (ISP_CTRL
 * CFG_UPD_PERMANENT), as in vendor's single-sensor path, which never forces
 * an update while streaming (is_upd only for a readback mode change, several
 * sensors or a double frame: rkisp.c:777, 819, 842, 921-924).
 */
#define RKISP2_LDCH_F_LATCH_CHANGE	BIT(1)
#define RKISP2_LDCH_F_LATCH_ON		BIT(2)
/*
 * TWO_STEP: an enable from off writes the mesh base and sizes with LDCH_STS
 * bit 0 clear; the next params application sets bit 0, so the mesh is
 * latched one frame before LDCH runs on it. Before setting bit 0, a set
 * MAP_ERR (bit 29) is written back once (write-1-to-clear, unconfirmed:
 * vendor never writes it; written only when it reads set).
 */
#define RKISP2_LDCH_F_TWO_STEP		BIT(3)
/*
 * SMALL: vendor's big mode rule for the whole stream. Vendor sets
 * ISP_CTRL1 BIGMODE_FORCE_EN | BIGMODE_MANUAL only when the input is wider
 * than 2688 or larger than 2688x1536 (rkisp_params_check_bigmode_v3x(),
 * rkisp_params_first_cfg_v3x(), isp_params_v3x.c:15-16, 4377-4379,
 * 4431-4433); this driver's HIST_BIG and CAC handlers always set them.
 * With SMALL and a small sink every params application clears them again.
 */
#define RKISP2_LDCH_F_SMALL		BIT(4)
#define RKISP2_BIGMODE_WIDTH		2688
#define RKISP2_BIGMODE_SIZE		(2688 * 1536)
#define RKISP2_BIGMODE_BITS		(ISP3X_BIGMODE_FORCE_EN | ISP3X_BIGMODE_MANUAL)
/*
 * FORCE_UPD: write LDCH_STS bit 31 (ISP3X_LDCH_FORCE_UPD) together with
 * bit 0 whenever a mesh is programmed or LDCH is enabled. ISP39 sets it to
 * make LDCH take a new mesh without an ISP shadow update
 * (stream_self_update(), ldc_enable_mi(), capture_v39.c:414, 800); ISP30
 * vendor code never sets it but clears it after its forced update
 * (rkisp.c:937).
 */
#define RKISP2_LDCH_F_FORCE_UPD		BIT(5)
/*
 * RMW: with GUARD, end the guard as vendor does, byte for byte: read
 * LDCH_STS back after the wait and write it with only bits 0 and 31
 * cleared (rkisp.c:934-938), so a set MAP_ERR (bit 29) and bit 30 are
 * written back as read. Plain GUARD writes them as 0. If MAP_ERR is
 * write-1-to-clear (unconfirmed), vendor's multi-sensor readback clears it
 * before every frame and this driver never did.
 */
#define RKISP2_LDCH_F_RMW		BIT(6)
/*
 * CLR_ERR: at every frame end while LDCH is on, a set MAP_ERR is written
 * back (write-1-to-clear attempt) before the next params buffer and the
 * next readback frame; counted in ldch_exp.map_clr.
 */
#define RKISP2_LDCH_F_CLR_ERR		BIT(7)
/* The highest ldch_mode */
#define RKISP2_LDCH_MODE_MAX		9

#define RKISP2_GAIN_SUPPORTED	(RKISP2_GAIN_LSC | RKISP2_GAIN_DRC | \
				 RKISP2_GAIN_DHAZ | RKISP2_GAIN_3DLUT | \
				 RKISP2_GAIN_BAY3D)

/*
 * Bayer 3DNR. BAY3D_CTRL bits 13:0 are the fields vendor writes (bit 13 is
 * the online bandwidth save); anything above is left to the hardware. The
 * MI_WR_CTRL2 bits vendor isp_bay3d_enable() sets so that each channel
 * reads and writes its buffer in place every frame.
 */
#define RKISP2_BAY3D_CTRL_FIELDS	GENMASK(13, 0)
#define RKISP2_BAY3D_BWSAVE		BIT(13)
#define RKISP2_BAY3D_MI_UPD	(ISP3X_BAY3D_IIR_WR_AUTO_UPD | \
				 ISP3X_BAY3D_CUR_WR_AUTO_UPD | \
				 ISP3X_BAY3D_DS_WR_AUTO_UPD | \
				 ISP3X_BAY3D_IIRSELF_UPD | \
				 ISP3X_BAY3D_CURSELF_UPD | \
				 ISP3X_BAY3D_DSSELF_UPD | \
				 ISP3X_BAY3D_RDSELF_UPD)
/* Settle time after the ISP stop before the 3DNR memory is freed. */
#define RKISP2_BAY3D_SETTLE_MS		50

/*
 * HDR merge. HDRMGE_CTRL bit 0 is the module enable, bit 1 the short frame
 * base (vendor isp_hdrmge_config()) and bits 3:2 the exposure mode vendor's
 * CSI setup writes (csi.c SW_HDRMGE_MODE_FRAMEX2). Nothing else of the
 * register is written; the driver keeps what it wrote in params->hdrmge_ctrl
 * and never reads the register back. ISP3X_GAIN_CTRL bit 31 reads back set
 * on a running ISP (see rkisp2_params_gain()) and is not written back.
 */
#define RKISP2_HDRMGE_EN		ISP3X_MODULE_EN
#define RKISP2_HDRMGE_S_BASE		BIT(1)
#define RKISP2_HDRMGE_MODE_X2		BIT(2)
#define RKISP2_GAIN_CTRL_STATUS		BIT(31)

/* LDCH is on, or about to be: gain and LDCH exclude each other. */
static bool rkisp2_params_ldch_active(struct rkisp2_params *params)
{
	return params->ldch_on || params->ldch_exp.arm ||
	       rkisp2_read(params->rkisp2, ISP3X_LDCH_STS) & ISP3X_MODULE_EN;
}

static inline void
rkisp2_param_set_bits(struct rkisp2_params *params, u32 reg, u32 bit_mask)
{
	u32 val;

	val = rkisp2_read(params->rkisp2, reg);
	rkisp2_write(params->rkisp2, reg, val | bit_mask);
}

static inline void
rkisp2_param_clear_bits(struct rkisp2_params *params, u32 reg, u32 bit_mask)
{
	u32 val;

	val = rkisp2_read(params->rkisp2, reg);
	rkisp2_write(params->rkisp2, reg, val & ~bit_mask);
}

/*
 * Program one BLS measure window. The struct gives a full-frame window; in
 * dual-ISP mode each core gets its half (rkisp2_unite_window()). The stop
 * registers take the end coordinate, as in vendor isp_bls_config().
 */
static void rkisp2_params_bls_window(struct rkisp2_params *params,
				     const struct rkisp2_isp_window *win,
				     u32 h_start, u32 h_stop,
				     u32 v_start, u32 v_stop)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int core;

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		u32 h_size = win->h_size;
		u32 h_offs = win->h_offs;

		if (rkisp2_is_unite(rkisp2))
			rkisp2_unite_window(core, h_size, h_offs,
					    &h_size, &h_offs);

		rkisp2_write_core(rkisp2, core, h_start, h_offs);
		rkisp2_write_core(rkisp2, core, h_stop, h_offs + h_size);
		rkisp2_write_core(rkisp2, core, v_start, win->v_offs);
		rkisp2_write_core(rkisp2, core, v_stop,
				  win->v_offs + win->v_size);
	}
}

static void rkisp2_params_bls(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_bls *arg = block.bls;
	u32 control;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP_BLS_CTRL, ISP_BLS_ENA | ISP_BLS_BLS1_EN);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	control = ISP_BLS_ENA;

	/*
	 * Our fixed values are Bayer positions (A/B/C/D), so both
	 * subtractors are written straight through. Vendor isp_bls_config()
	 * swizzles R/Gr/Gb/B onto A/B/C/D from the Bayer pattern because
	 * rkaiq sends colors; do not copy that here.
	 */
	if (arg->bls1_en) {
		rkisp2_write(params->rkisp2, ISP_BLS1_A_FIXED, arg->bls1_fixed_val.a);
		rkisp2_write(params->rkisp2, ISP_BLS1_B_FIXED, arg->bls1_fixed_val.b);
		rkisp2_write(params->rkisp2, ISP_BLS1_C_FIXED, arg->bls1_fixed_val.c);
		rkisp2_write(params->rkisp2, ISP_BLS1_D_FIXED, arg->bls1_fixed_val.d);
		control |= ISP_BLS_BLS1_EN;
	}

	if (!arg->enable_auto) {
		rkisp2_write(params->rkisp2, ISP_BLS_A_FIXED, arg->bls_fixed_val.a);
		rkisp2_write(params->rkisp2, ISP_BLS_B_FIXED, arg->bls_fixed_val.b);
		rkisp2_write(params->rkisp2, ISP_BLS_C_FIXED, arg->bls_fixed_val.c);
		rkisp2_write(params->rkisp2, ISP_BLS_D_FIXED, arg->bls_fixed_val.d);

		/* Set fixed mode */
		rkisp2_write(params->rkisp2, ISP_BLS_CTRL, control);
		return;
	}

	if (arg->enabled_windows & BIT(1)) {
		rkisp2_params_bls_window(params, &arg->bls_window2,
					 ISP_BLS_H2_START, ISP_BLS_H2_STOP,
					 ISP_BLS_V2_START, ISP_BLS_V2_STOP);
		control |= ISP_BLS_WINDOW_2;
	}

	if (arg->enabled_windows & BIT(0)) {
		rkisp2_params_bls_window(params, &arg->bls_window1,
					 ISP_BLS_H1_START, ISP_BLS_H1_STOP,
					 ISP_BLS_V1_START, ISP_BLS_V1_STOP);
		control |= ISP_BLS_WINDOW_1;
	}

	rkisp2_write(params->rkisp2, ISP_BLS_SAMPLES,
		     arg->bls_samples);

	control |= ISP_BLS_MODE_MEASURED;
	rkisp2_write(params->rkisp2, ISP_BLS_CTRL, control);
}

static void rkisp2_params_awb_gains(struct rkisp2_params *params,
				    union rkisp2_params_block block)
{
	const struct rkisp2_params_awb_gains *arg = block.awb_gains;
	unsigned int i;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, RKISP2_CIF_ISP_CTRL,
					RKISP2_CIF_ISP_CTRL_ISP_AWB_ENA);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	for (i = 0; i < ARRAY_SIZE(arg->gains); i++) {
		rkisp2_write(params->rkisp2, ISP21_AWB_GAIN0_G + i * 8,
			     arg->gains[i].gr << 16 | arg->gains[i].gb);
		rkisp2_write(params->rkisp2, ISP21_AWB_GAIN0_RB + i * 8,
			     arg->gains[i].r << 16 | arg->gains[i].b);
	}

	rkisp2_param_set_bits(params, RKISP2_CIF_ISP_CTRL,
			      RKISP2_CIF_ISP_CTRL_ISP_AWB_ENA);
}

static void rkisp2_params_csm_reset(struct rkisp2_params *params)
{
	/* Write back the default values. */
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_0, 0x80);
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_1, 0);
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_2, 0);
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_3, 0);
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_4, 0x80);
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_5, 0);
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_6, 0);
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_7, 0);
	rkisp2_write(params->rkisp2, RKISP2_CIF_ISP_CC_COEFF_8, 0x80);
}

static void rkisp2_params_csm(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_csm *arg = block.csm;
	unsigned int i, j, k = 0;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_params_csm_reset(params);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	/*
	 * Vendor isp_csm_config() packs the Y and C offsets into the first
	 * coefficient register. Zero offsets are written when the fields are
	 * zero, which is also what writing the bare coefficient did before.
	 */
	for (i = 0; i < 3; i++) {
		for (j = 0; j < 3; j++) {
			u32 val = arg->coeff[i][j] & 0x1ff;

			if (k == 0)
				val |= (arg->y_offset & 0x3f) << 24 |
				       (arg->c_offset & 0xff) << 16;
			rkisp2_write(params->rkisp2,
				     RKISP2_CIF_ISP_CC_COEFF_0 + 4 * k++, val);
		}
	}

	/*
	 * Vendor always sets both full-range bits here. Stream start follows
	 * the source pad instead (rkisp2_config_isp()), so only override that
	 * when asked.
	 */
	if (arg->full_range)
		rkisp2_param_set_bits(params, RKISP2_CIF_ISP_CTRL,
				      RKISP2_CIF_ISP_CTRL_ISP_CSM_Y_FULL_ENA |
				      RKISP2_CIF_ISP_CTRL_ISP_CSM_C_FULL_ENA);
}

static void rkisp2_params_ccm(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_ccm *arg = block.ccm;
	unsigned int i;
	u32 control = 0;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP_CCM_CTRL, ISP_CCM_EN);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	for (i = 0; i < 3; i++) {
		rkisp2_write(params->rkisp2, ISP_CCM_COEFF0_R + 8 * i,
			     ISP3X_CCM_COEFF(arg->coeff[i][0], arg->coeff[i][1]));
		rkisp2_write(params->rkisp2, ISP_CCM_COEFF1_R + 8 * i,
			     ISP3X_CCM_COEFF(arg->coeff[i][2], arg->offset[i]));
	}

	rkisp2_write(params->rkisp2, ISP_CCM_COEFF0_Y,
		     ISP3X_CCM_COEFF(arg->y_coeff[0], arg->y_coeff[1]));
	rkisp2_write(params->rkisp2, ISP_CCM_COEFF1_Y, arg->y_coeff[2]);

	for (i = 0; i < 8; i++)
		rkisp2_write(params->rkisp2, ISP_CCM_ALP_Y0 + 4 * i,
			     ISP3X_CCM_COEFF(arg->alp[2 * i], arg->alp[2 * i + 1]));
	rkisp2_write(params->rkisp2, ISP_CCM_ALP_Y8, arg->alp[16]);

	rkisp2_write(params->rkisp2, ISP_CCM_BOUND_BIT, arg->inflection_point);

	if (!arg->high_y_alpha_adj_en)
		control = ISP3X_CCM_HIGHY_ADJ_DIS;
	control |= ISP_CCM_EN;
	rkisp2_write(params->rkisp2, ISP_CCM_CTRL, control);
}

static void rkisp2_params_goc(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_goc *arg = block.goc;
	unsigned int i;
	u32 control = 0;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_GAMMA_OUT_CTRL,
					ISP3X_GAMMA_OUT_CTRL_EN);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	for (i = 0; i < RKISP2_ISP_GAMMA_OUT_MAX_SEGMENTS >> 1; i++)
		rkisp2_write(params->rkisp2,
			     ISP3X_GAMMA_OUT_Y0 + 4 * i,
			     ISP3X_GAMMA_OUT_SAMPLE(arg->gamma_y[2 * i],
						  arg->gamma_y[2 * i + 1]));

	rkisp2_write(params->rkisp2, ISP3X_GAMMA_OUT_Y24,
		     arg->gamma_y[RKISP2_ISP_GAMMA_OUT_MAX_SEGMENTS - 1]);

	rkisp2_write(params->rkisp2, ISP3X_GAMMA_OUT_OFFSET, arg->offset);

	/*
	 * Bit 1 (equ_segm) and bit 2 (finalx4_dense_en) are independent, as
	 * in vendor isp_goc_config().
	 */
	if (arg->mode == RKISP2_ISP_GOC_MODE_EQUIDISTANT)
		control |= ISP3X_GAMMA_OUT_CTRL_MODE_EQUIDISTANT;
	if (arg->segments == RKISP2_ISP_GOC_SEGMENTS_48)
		control |= ISP3X_GAMMA_OUT_CTRL_SEGMENTS_48;
	control |= ISP3X_GAMMA_OUT_CTRL_EN;
	rkisp2_write(params->rkisp2, ISP3X_GAMMA_OUT_CTRL, control);
}

static void rkisp2_params_lsc(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_lsc *arg = block.lsc;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	u32 sram_addr;
	u32 data;
	unsigned int i, j, table_i;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		/* Vendor isp_lsc_enable(): turning LSC off drops its gain bit. */
		if (rkisp2_read(rkisp2, ISP3X_LSC_CTRL) & ISP3X_LSC_CTRL_EN) {
			rkisp2_param_clear_bits(params, ISP3X_LSC_CTRL,
						ISP3X_LSC_CTRL_EN);
			rkisp2_param_clear_bits(params, ISP3X_GAIN_CTRL,
						RKISP2_GAIN_LSC);
		}
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	if (arg->set_active_table_when == RKISP2_ISP_LSC_SET_ACTIVE_TABLE_BEFORE)
		rkisp2_write(rkisp2, ISP3X_LSC_TABLE_SEL, arg->active_table ? 1 : 0);

	/*
	 * - No need to disable the lsc before writing the table
	 * - Table 0 starts at 0, table 1 starts at 153.
	 * - TABLE_SEL selects which table is active, but programming the tables
	 *   is done by just writing to the right address.
	 * - The address automatically increments, so no need to increment it.
	 */

	for (table_i = 0; table_i < 2; table_i++) {
		if (!arg->write_table[table_i])
			continue;

		sram_addr = table_i * 153;

		rkisp2_write(rkisp2, ISP3X_LSC_R_TABLE_ADDR, sram_addr);
		rkisp2_write(rkisp2, ISP3X_LSC_GR_TABLE_ADDR, sram_addr);
		rkisp2_write(rkisp2, ISP3X_LSC_B_TABLE_ADDR, sram_addr);
		rkisp2_write(rkisp2, ISP3X_LSC_GB_TABLE_ADDR, sram_addr);

		/* Program data tables (table size is 9 * 17 = 153) */
		for (i = 0; i < RKISP2_ISP_LSC_SAMPLES_MAX; i++) {
			const __u16 *r_row = arg->r_data_tbl[table_i][i];
			const __u16 *gr_row = arg->gr_data_tbl[table_i][i];
			const __u16 *gb_row = arg->gb_data_tbl[table_i][i];
			const __u16 *b_row = arg->b_data_tbl[table_i][i];

			/*
			 * 17 sectors with 2 values in one DWORD = 9
			 * DWORDs (2nd value of last DWORD unused)
			 */
			for (j = 0; j < RKISP2_ISP_LSC_SAMPLES_MAX / 2; j++) {
				rkisp2_write(rkisp2, ISP3X_LSC_R_TABLE_DATA,
					     ISP3X_LSC_TABLE_DATA(r_row[2 * j],
								  r_row[2 * j + 1]));
				rkisp2_write(rkisp2, ISP3X_LSC_GR_TABLE_DATA,
					     ISP3X_LSC_TABLE_DATA(gr_row[2 * j],
								  gr_row[2 * j + 1]));
				rkisp2_write(rkisp2, ISP3X_LSC_GB_TABLE_DATA,
					     ISP3X_LSC_TABLE_DATA(gb_row[2 * j],
								  gb_row[2 * j + 1]));
				rkisp2_write(rkisp2, ISP3X_LSC_B_TABLE_DATA,
					     ISP3X_LSC_TABLE_DATA(b_row[2 * j],
								  b_row[2 * j + 1]));
			}

			rkisp2_write(rkisp2, ISP3X_LSC_R_TABLE_DATA,
				     ISP3X_LSC_TABLE_DATA(r_row[2 * j], 0));
			rkisp2_write(rkisp2, ISP3X_LSC_GR_TABLE_DATA,
				     ISP3X_LSC_TABLE_DATA(gr_row[2 * j], 0));
			rkisp2_write(rkisp2, ISP3X_LSC_GB_TABLE_DATA,
				     ISP3X_LSC_TABLE_DATA(gb_row[2 * j], 0));
			rkisp2_write(rkisp2, ISP3X_LSC_B_TABLE_DATA,
				     ISP3X_LSC_TABLE_DATA(b_row[2 * j], 0));

		}
	}

	/* Program grid sizes and interpolation gradients */
	for (i = 0; i < RKISP2_ISP_LSC_SECTORS_TBL_SIZE_MAX / 2; i++) {
		/* program x size tables */
		data = ISP3X_LSC_SECT_SIZE(arg->x_sizes[i * 2],
					   arg->x_sizes[i * 2 + 1]);
		rkisp2_write(rkisp2, ISP3X_LSC_XSIZE(i), data);

		/* program x grad tables */
		data = ISP3X_LSC_GRAD_SIZE(arg->x_grads[i * 2],
					   arg->x_grads[i * 2 + 1]);
		rkisp2_write(rkisp2, ISP3X_LSC_XGRAD(i), data);

		/* program y size tables */
		data = ISP3X_LSC_SECT_SIZE(arg->y_sizes[i * 2],
					   arg->y_sizes[i * 2 + 1]);
		rkisp2_write(rkisp2, ISP3X_LSC_YSIZE(i), data);

		/* program y grad tables */
		data = ISP3X_LSC_GRAD_SIZE(arg->y_grads[i * 2],
					   arg->y_grads[i * 2 + 1]);
		rkisp2_write(rkisp2, ISP3X_LSC_YGRAD(i), data);
	}

	rkisp2_write(rkisp2, ISP3X_LSC_TABLE_SEL, arg->active_table ? 1 : 0);

	data = 0;
	if (arg->window_mode)
		data |= ISP3X_LSC_SECTOR_16X16;
	/*
	 * Vendor isp_lsc_config() sets the pre-read start mode whenever the
	 * ISP is not a single device, which on RK3588 means unite. The other
	 * ctrl bits have no ISP30 config field. Disable (above) clears gain
	 * bit 8 as vendor isp_lsc_enable() does.
	 */
	if (rkisp2_is_unite(rkisp2))
		data |= ISP3X_LSC_PRE_RD_ST_MODE;
	data |= ISP3X_LSC_CTRL_EN;

	rkisp2_param_set_bits(params, ISP3X_LSC_CTRL, data);
}

static void __rkisp2_params_crop(struct rkisp2_params *params,
				 const struct rkisp2_params_crop *arg,
				 __u16 flags)
{
	unsigned int i;

	/*
	 * Based on the params provided by userspace and the ISP stream
	 * configurations and validation, determine the input and output
	 * rectangles. Then delegate to the resizer routines about how to
	 * configure the dual crop + resizer.
	 *
	 * This handler has a different pattern from the other params handlers
	 * because the crop + resizer is always active (depending on the stream
	 * configuration), and the hardware configuration is only adjusted
	 * based on the parameters.
	 */

	if (!(flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE) &&
	    !(flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE))
		return;

	for (i = 0; i < 2; i++) {
		struct rkisp2_resizer *rsz = &params->rkisp2->resizer_devs[i];

		const struct rkisp2_isp_window *window =
			(i == 0 ? &arg->mp_crop : &arg->sp_crop);
		u16 en_mask =
			(i == 0 ? RKISP2_ISP_CROP_ENABLE_MAIN :
				  RKISP2_ISP_CROP_ENABLE_SELF);

		/*
		 * This is input of the combined dual crop + resizer. When crop
		 * is disabled (either by crop_en flags or by disabling the
		 * entire block), the input size will instead be set to equal
		 * ISP sink size (corresponding to output of IS). They are
		 * clamped to the min/max sizes.
		 */
		struct v4l2_rect crop = {
			.left = window->h_offs,
			.top = window->v_offs,
			.width = window->h_size,
			.height = window->v_size
		};

		/*
		 * Resizer (and dual crop if applicable) always needs to be
		 * handled to do format conversion and resizing to achieve the
		 * requested format type and size for the stream.
		 */
		if (!(arg->crop_en & en_mask) ||
		    (flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE)) {
			crop = rsz->sink_size;
		}

		/*
		 * Resizer does not work in raw mode but dual crop does, so
		 * make crop = source_size if we are in raw mode. If there is
		 * no dual crop then whatever.
		 *
		 * TODO Use image stabilizer to do the correction in the case
		 * that there is no dual crop. This logic should be in the
		 * resizer code.
		 */
		if (!v4l2_is_format_yuv(rsz->source_fmt_info)) {
			/* Match the crop size to the source size first */
			if (crop.width != rsz->source_size.width ||
			    crop.height != rsz->source_size.height) {
				crop.width = rsz->source_size.width;
				crop.height = rsz->source_size.height;
			}
		}

		/*
		 * Out-of-bounds rectangles just produces garbage data and
		 * doesn't break the hardware so don't correct for it.
		 */

		/*
		 * TODO Invalidate invalid stream configurations in rkisp2_params_vb2_buf_prepare
		 *
		 * We should validate configurations that would cause
		 * memory-related or hardware-breaking errors in buf_prepare
		 * (like crop != source_size on raw mode). Other non-breaking
		 * errors we can just forward the parameters to hardware as-is
		 * and let userspace deal with the consequences. They shouldn't
		 * be setting bad parameters (as long as it doesn't break the
		 * system).
		 */

		rkisp2_resizer_configure(rsz, &crop);
	}
}

static void rkisp2_params_crop(struct rkisp2_params *params,
			       union rkisp2_params_block block)
{
	const struct rkisp2_params_crop *arg = block.crop;

	__rkisp2_params_crop(params, arg, block.header->flags);
}

static void rkisp2_params_crop_init(struct rkisp2_params *params)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;

	/* Create an initial crop configuration to configure */
	struct rkisp2_params_crop arg = {
		.header.type = RKISP2_PARAMS_BLOCK_CROP,
		.header.flags = 0,
		.header.size = sizeof(struct rkisp2_params_crop),
		.crop_en = RKISP2_ISP_CROP_ENABLE_MAIN | RKISP2_ISP_CROP_ENABLE_SELF,

		.mp_crop.h_offs = 0,
		.mp_crop.v_offs = 0,
		.mp_crop.h_size = rkisp2->resizer_devs[0].source_size.width,
		.mp_crop.v_size = rkisp2->resizer_devs[0].source_size.height,

		.sp_crop.h_offs = 0,
		.sp_crop.v_offs = 0,
		.sp_crop.h_size = rkisp2->resizer_devs[1].source_size.width,
		.sp_crop.v_size = rkisp2->resizer_devs[1].source_size.height
	};

	dev_dbg(rkisp2->dev,
		"%s: set mp crop to %dx%d\n",
		__func__, arg.mp_crop.h_size, arg.mp_crop.v_size);

	__rkisp2_params_crop(params, &arg, V4L2_ISP_PARAMS_FL_BLOCK_ENABLE);
}

/*
 * Weight n of a grid with n_cols columns, for one core. On a single core it
 * is the weight the IPA gave; in unite mode a core's cell takes the weight of
 * the grid cell it is half of (see rkisp2_unite_col()).
 */
static u8 rkisp2_hist_weight(struct rkisp2_device *rkisp2, unsigned int core,
			     const __u8 *weights, unsigned int n,
			     unsigned int n_cols)
{
	if (!rkisp2_is_unite(rkisp2))
		return weights[n];

	return weights[(n / n_cols) * n_cols +
		       rkisp2_unite_col(core, n % n_cols, n_cols)];
}

static void rkisp2_params_ae_lite(struct rkisp2_params *params,
				  union rkisp2_params_block block)
{
	const struct rkisp2_params_ae_lite *arg = block.ae_lite;
	unsigned int core;
	u32 control;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP_RAWAE_LITE_CTRL,
					ISP3X_RAWAE_LITE_EN);
		params->meas_3a &= ~ISP2X_3A_RAWAE_CH0;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	/*
	 * \todo clamp these: width and height must be even, min size is 16x4,
	 * and total height must be < frame height
	 */
	for (core = 0; core < rkisp2_num_cores(params->rkisp2); core++) {
		u32 h_size = arg->meas_window.h_size;
		u32 h_offs = arg->meas_window.h_offs;

		if (rkisp2_is_unite(params->rkisp2))
			rkisp2_unite_window(core, h_size, h_offs,
					    &h_size, &h_offs);

		rkisp2_write_core(params->rkisp2, core, ISP_RAWAE_LITE_BLK_SIZ,
				  ISP3X_RAWAE_LITE_H(h_size) |
				  ISP3X_RAWAE_LITE_V(arg->meas_window.v_size));
		rkisp2_write_core(params->rkisp2, core, ISP_RAWAE_LITE_OFFSET,
				  ISP3X_RAWAE_LITE_H(h_offs) |
				  ISP3X_RAWAE_LITE_V(arg->meas_window.v_offs));
	}

	/* Tap select, as in vendor isp_rawaelite_config(). 0 is the reset tap. */
	control = rkisp2_read(params->rkisp2, ISP3X_VI_ISP_PATH);
	control &= ~ISP3X_RAWAE012_SEL(3);
	control |= ISP3X_RAWAE012_SEL(arg->rawae_sel);
	rkisp2_write(params->rkisp2, ISP3X_VI_ISP_PATH, control);

	control = arg->window_num ? ISP3X_RAWAE_LITE_WNDNUM : 0;
	control |= ISP3X_RAWAE_LITE_EN;

	rkisp2_param_set_bits(params, ISP_RAWAE_LITE_CTRL,
			      control);
	/* TODO figure out CH1 and CH2 */
	params->meas_3a |= ISP2X_3A_RAWAE_CH0;
}

static void rkisp2_params_hist_lite(struct rkisp2_params *params,
				    union rkisp2_params_block block)
{
	const struct rkisp2_params_hist_lite *arg = block.hist_lite;
	unsigned int i, core;
	u32 control;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP_RAWHIST_LITE_BASE, ISP_RAWHIST_CTRL_EN);
		params->meas_3a &= ~ISP2X_3A_RAWHIST_CH0;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	rkisp2_write(params->rkisp2, ISP_RAWHIST_LITE_RAW2Y_CC,
		     ISP_RAWHIST_RAW2Y_CC_RCC(arg->coeffs.r) |
		     ISP_RAWHIST_RAW2Y_CC_GCC(arg->coeffs.g) |
		     ISP_RAWHIST_RAW2Y_CC_BCC(arg->coeffs.b));

	for (core = 0; core < rkisp2_num_cores(params->rkisp2); core++) {
		u32 h_size = arg->meas_window.h_size;
		u32 h_offs = arg->meas_window.h_offs;

		if (rkisp2_is_unite(params->rkisp2))
			rkisp2_unite_window(core, h_size, h_offs,
					    &h_size, &h_offs);

		rkisp2_write_core(params->rkisp2, core, ISP_RAWHIST_LITE_SIZE,
				  ISP_RAWHIST_H_SIZE(h_size) |
				  ISP_RAWHIST_V_SIZE(arg->meas_window.v_size));
		rkisp2_write_core(params->rkisp2, core, ISP_RAWHIST_LITE_OFFS,
				  ISP_RAWHIST_H_OFFS(h_offs) |
				  ISP_RAWHIST_V_OFFS(arg->meas_window.v_offs));

		for (i = 0; i < 6; i++) {
			u8 w[4];
			unsigned int j;

			for (j = 0; j < 4; j++)
				w[j] = rkisp2_hist_weight(params->rkisp2, core,
							  arg->weights,
							  4 * i + j, 5);

			rkisp2_write_core(params->rkisp2, core,
					  ISP_RAWHIST_LITE_WEIGHT + 4 * i,
					  ISP_RAWHIST_LITE_WEIGHT_WND0(w[0]) |
					  ISP_RAWHIST_LITE_WEIGHT_WND1(w[1]) |
					  ISP_RAWHIST_LITE_WEIGHT_WND2(w[2]) |
					  ISP_RAWHIST_LITE_WEIGHT_WND3(w[3]));
		}

		rkisp2_write_core(params->rkisp2, core,
				  ISP_RAWHIST_LITE_WEIGHT + 4 * 6,
				  ISP_RAWHIST_LITE_WEIGHT_WND0(
					rkisp2_hist_weight(params->rkisp2, core,
							   arg->weights, 24, 5)));
	}

	control = ISP_RAWHIST_CTRL_EN |
		  ISP_RAWHIST_CTRL_STEPSIZE(arg->stepsize) |
		  ISP_RAWHIST_CTRL_MODE(arg->mode) |
		  ISP_RAWHIST_CTRL_WATERLINE(arg->waterline) |
		  ISP_RAWHIST_CTRL_DATA_SEL(arg->data_sel);
	rkisp2_write(params->rkisp2, ISP_RAWHIST_LITE_CTRL, control);
	// I think you can choose the channels in VI_ISP_PATH
	params->meas_3a |= ISP2X_3A_RAWHIST_CH0;
}

static void rkisp2_params_hist_big(struct rkisp2_params *params,
				   union rkisp2_params_block block)
{
	const struct rkisp2_params_hist_big *arg = block.hist_big;
	unsigned int i, core, reg_base, ctrl, n_cols;
	u32 control;

	switch (block.header->type) {
	case RKISP2_PARAMS_BLOCK_HIST_BIG0:
		reg_base = ISP_RAWHIST_BIG1_BASE;
		break;
	case RKISP2_PARAMS_BLOCK_HIST_BIG1:
		reg_base = ISP_RAWHIST_BIG2_BASE;
		break;
	case RKISP2_PARAMS_BLOCK_HIST_BIG2:
		reg_base = ISP_RAWHIST_BIG3_BASE;
		break;
	default:
		WARN_ONCE(1, "invalid big histogram base %x\n", reg_base);
		return;
	}

	ctrl = reg_base + ISP_RAWHIST_BIG_CTRL;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ctrl, ISP_RAWHIST_CTRL_EN);
		params->meas_3a &= ~ISP2X_3A_RAWHIST_BIG;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	/* window_num 0 and 1 are a 5x5 grid, 2 and 3 a 15x15 grid. */
	n_cols = (arg->window_num & ISP_RAWHIST_BIG_CTRL_WND_MASK) >= 2 ? 15 : 5;

	rkisp2_write(params->rkisp2, reg_base + ISP_RAWHIST_BIG_RAW2Y_CC,
		     ISP_RAWHIST_RAW2Y_CC_RCC(arg->coeffs.r) |
		     ISP_RAWHIST_RAW2Y_CC_GCC(arg->coeffs.g) |
		     ISP_RAWHIST_RAW2Y_CC_BCC(arg->coeffs.b));

	for (core = 0; core < rkisp2_num_cores(params->rkisp2); core++) {
		u32 h_size = arg->meas_window.h_size;
		u32 h_offs = arg->meas_window.h_offs;

		if (rkisp2_is_unite(params->rkisp2))
			rkisp2_unite_window(core, h_size, h_offs,
					    &h_size, &h_offs);

		rkisp2_write_core(params->rkisp2, core,
				  reg_base + ISP_RAWHIST_BIG_SIZE,
				  ISP_RAWHIST_H_SIZE(h_size) |
				  ISP_RAWHIST_V_SIZE(arg->meas_window.v_size));
		rkisp2_write_core(params->rkisp2, core,
				  reg_base + ISP_RAWHIST_BIG_OFFS,
				  ISP_RAWHIST_H_OFFS(h_offs) |
				  ISP_RAWHIST_V_OFFS(arg->meas_window.v_offs));

		/*
		 * WEIGHT_BASE is a write port, not 16 registers: vendor
		 * isp_rawhstbig_cfg_sram() writes all 45 words (225 weights,
		 * 5 per word) to the same address. The grid in the SRAM is
		 * always 15 columns wide; a 5x5 grid fills the top-left
		 * corner and the rest is zero. Offsets 0x44..0x7c that the
		 * old loop wrote are not weight registers, and weights 80..224
		 * were never written.
		 */
		for (i = 0; i < RKISP2_ISP_HIST_WEIGHT_GRIDS_SIZE_BIG / 5; i++) {
			u8 w[5];
			unsigned int j;

			for (j = 0; j < 5; j++) {
				unsigned int n = 5 * i + j;
				unsigned int row = n / 15, col = n % 15;

				w[j] = row < n_cols && col < n_cols ?
				       rkisp2_hist_weight(params->rkisp2, core,
							  arg->weights,
							  row * n_cols + col,
							  n_cols) : 0;
			}

			rkisp2_write_core(params->rkisp2, core,
					  reg_base + ISP_RAWHIST_BIG_WEIGHT_BASE,
					  ISP_RAWHIST_BIG_WEIGHT_WND0(w[0]) |
					  ISP_RAWHIST_BIG_WEIGHT_WND1(w[1]) |
					  ISP_RAWHIST_BIG_WEIGHT_WND2(w[2]) |
					  ISP_RAWHIST_BIG_WEIGHT_WND3(w[3]) |
					  ISP_RAWHIST_BIG_WEIGHT_WND4(w[4]));
		}
	}

	rkisp2_param_set_bits(params, ISP_CTRL1, ISP21_BIGMODE_MODE | ISP21_BIGMODE_FORCE_EN);

	control = ISP_RAWHIST_CTRL_EN |
		  ISP_RAWHIST_CTRL_STEPSIZE(arg->stepsize) |
		  ISP_RAWHIST_CTRL_MODE(arg->mode) |
		  ISP_RAWHIST_CTRL_WATERLINE(arg->waterline) |
		  ISP_RAWHIST_CTRL_DATA_SEL(arg->data_sel) |
		  (arg->window_num & ISP_RAWHIST_BIG_CTRL_WND_MASK);
	rkisp2_write(params->rkisp2, ctrl, control);
	params->meas_3a |= ISP2X_3A_RAWHIST_BIG;
}

static void rkisp2_params_awb_meas(struct rkisp2_params *params,
				   union rkisp2_params_block block)
{
	const struct rkisp2_params_awb_meas *arg = block.awb_meas;
	unsigned int i, core;
	u32 val;
	u32 control = 0;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_RAWAWB_CTRL,
					ISP3X_RAWAWB_CTRL_EN);
		params->meas_3a &= ~ISP2X_3A_RAWAWB;
		rkisp2_param_clear_bits(params, ISP21_RAWAWB_BLK_CTRL, 0x1);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	for (core = 0; core < rkisp2_num_cores(params->rkisp2); core++) {
		u32 h_size = arg->meas_window.h_size;
		u32 h_offs = arg->meas_window.h_offs;

		if (rkisp2_is_unite(params->rkisp2))
			rkisp2_unite_window(core, h_size, h_offs,
					    &h_size, &h_offs);

		rkisp2_write_core(params->rkisp2, core, ISP21_RAWAWB_WIN_OFFS,
				  ISP3X_RAWAWB_WIN(h_offs,
						   arg->meas_window.v_offs));
		rkisp2_write_core(params->rkisp2, core, ISP21_RAWAWB_WIN_SIZE,
				  ISP3X_RAWAWB_WIN(h_size,
						   arg->meas_window.v_size));
	}

	rkisp2_write(params->rkisp2, ISP21_RAWAWB_LIMIT_RG_MAX,
		     ISP3X_RAWAWB_LIMITS(arg->limits[1].r, arg->limits[1].g));
	rkisp2_write(params->rkisp2, ISP21_RAWAWB_LIMIT_BY_MAX,
		     ISP3X_RAWAWB_LIMITS(arg->limits[1].b, arg->limits[1].y));
	rkisp2_write(params->rkisp2, ISP21_RAWAWB_LIMIT_RG_MIN,
		     ISP3X_RAWAWB_LIMITS(arg->limits[0].r, arg->limits[0].g));
	rkisp2_write(params->rkisp2, ISP21_RAWAWB_LIMIT_BY_MIN,
		     ISP3X_RAWAWB_LIMITS(arg->limits[0].b, arg->limits[0].y));

	for (core = 0; core < rkisp2_num_cores(params->rkisp2); core++) {
		for (i = 0; i < RKISP2_ISP_AWB_COUNTS_SIZE / 5; i++) {
			u8 w[5];
			unsigned int j;

			for (j = 0; j < 5; j++)
				w[j] = rkisp2_hist_weight(params->rkisp2, core,
							  arg->weights,
							  5 * i + j, 15);

			val = (w[0] & 0x3f)
			    | ((w[1] & 0x3f) << 6)
			    | ((w[2] & 0x3f) << 12)
			    | ((w[3] & 0x3f) << 18)
			    | ((w[4] & 0x3f) << 24);
			rkisp2_write_core(params->rkisp2, core,
					  ISP21_RAWAWB_WRAM_DATA_BASE, val);
		}
	}

	// This options looks like it's required to get "useful" data out
	rkisp2_param_set_bits(params, ISP21_RAWAWB_BLK_CTRL, 0x1);

	/* This block now owns the engine: no full-AWB stats block. */
	params->meas_stats &= ~RKISP2_MEAS_RAWAWB;

	control |= ISP3X_RAWAWB_CTRL_EN;
	rkisp2_write(params->rkisp2, ISP3X_RAWAWB_CTRL, control);
	params->meas_3a |= ISP2X_3A_RAWAWB;
}

static void rkisp2_params_debayer(struct rkisp2_params *params,
				  union rkisp2_params_block block)
{
	const struct rkisp2_params_debayer *arg = block.debayer;
	u32 value;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_DEBAYER_CONTROL,
					ISP_DEBAYER_EN);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	/*
	 * Only touch the fields this handler owns, and keep other unknown
	 * bits. Bits 27:24 read 0xF in a vendor ISP30 stream (CONTROL =
	 * 0x0F000111), but vendor only ever writes 0 there
	 * (isp_debayer_config masks to ISP_DEBAYER_EN). Writing back the
	 * value read from them read back as 0x7, so write them as 0 like
	 * vendor does.
	 */
	value = rkisp2_read(params->rkisp2, ISP3X_DEBAYER_CONTROL);
	value &= ~(GENMASK(27, 24) | SW_DEBAYER_FILTER_G_EN |
		   SW_DEBAYER_FILTER_C_EN);
	value |= (arg->filter_c_en & 0x01) << 8 |
		 (arg->filter_g_en & 0x01) << 4;
	value |= ISP_DEBAYER_EN;
	rkisp2_write(params->rkisp2, ISP3X_DEBAYER_CONTROL, value);

	value = (arg->thed1 & 0x0f) << 12 |
		(arg->thed0 & 0x0f) << 8 |
		(arg->dist_scale & 0x0f) << 4 |
		(arg->max_ratio & 0x07) << 1 |
		(arg->clip_en & 0x01);
	rkisp2_write(params->rkisp2, ISP3X_DEBAYER_G_INTERP, value);

	value = (arg->filter1_coe[4] & 0x0f) << 16 |
		(arg->filter1_coe[3] & 0x0f) << 12 |
		(arg->filter1_coe[2] & 0x0f) << 8 |
		(arg->filter1_coe[1] & 0x0f) << 4 |
		(arg->filter1_coe[0] & 0x0f);
	rkisp2_write(params->rkisp2, ISP3X_DEBAYER_G_INTERP_FILTER1, value);

	value = (arg->filter2_coe[4] & 0x0f) << 16 |
		(arg->filter2_coe[3] & 0x0f) << 12 |
		(arg->filter2_coe[2] & 0x0f) << 8 |
		(arg->filter2_coe[1] & 0x0f) << 4 |
		(arg->filter2_coe[0] & 0x0f);
	rkisp2_write(params->rkisp2, ISP3X_DEBAYER_G_INTERP_FILTER2, value);

	value = (arg->hf_offset & 0xffff) << 16 |
		(arg->gain_offset & 0x0f) << 8 |
		(arg->offset & 0x1f);
	rkisp2_write(params->rkisp2, ISP3X_DEBAYER_OFFSET, value);

	value = (arg->shift_num & 0x03) << 16 |
		(arg->order_max & 0x1f) << 8 |
		(arg->order_min & 0x1f);
	rkisp2_write(params->rkisp2, ISP3X_DEBAYER_C_FILTER, value);
}

static void rkisp2_params_sdg(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_sdg *arg = block.sdg;
	unsigned int i;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_ISP_CTRL0,
					RKISP2_CIF_ISP_CTRL_ISP_GAMMA_IN_ENA);
		return;
	}

	/*
	 * One __u16 sample per register, as in vendor isp_sdg_config().
	 * Always program the tables, but only turn degamma on when asked.
	 * Vendor ISP30 loads the linear default tables with GAMMA_IN_ENA
	 * clear, so a present block without ENABLE leaves the bit alone.
	 */
	rkisp2_write(params->rkisp2, ISP3X_ISP_GAMMA_DX_LO, arg->gamma_dx0);
	rkisp2_write(params->rkisp2, ISP3X_ISP_GAMMA_DX_HI, arg->gamma_dx1);

	for (i = 0; i < RKISP2_ISP_DEGAMMA_CURVE_SIZE; i++) {
		rkisp2_write(params->rkisp2, ISP3X_ISP_GAMMA_R_Y_0 + i * 4,
			     arg->curve_r[i]);
		rkisp2_write(params->rkisp2, ISP3X_ISP_GAMMA_G_Y_0 + i * 4,
			     arg->curve_g[i]);
		rkisp2_write(params->rkisp2, ISP3X_ISP_GAMMA_B_Y_0 + i * 4,
			     arg->curve_b[i]);
	}

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE)
		rkisp2_param_set_bits(params, ISP3X_ISP_CTRL0,
				      RKISP2_CIF_ISP_CTRL_ISP_GAMMA_IN_ENA);
}

static void rkisp2_params_cproc(struct rkisp2_params *params,
				union rkisp2_params_block block)
{
	const struct rkisp2_params_cproc *arg = block.cproc;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_CPROC_CTRL,
					RKISP2_CIF_C_PROC_CTR_ENABLE);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	rkisp2_write(params->rkisp2, ISP3X_CPROC_CONTRAST, arg->contrast);
	rkisp2_write(params->rkisp2, ISP3X_CPROC_HUE, arg->hue);
	rkisp2_write(params->rkisp2, ISP3X_CPROC_SATURATION, arg->saturation);
	rkisp2_write(params->rkisp2, ISP3X_CPROC_BRIGHTNESS, arg->brightness);

	if (params->quantization != V4L2_QUANTIZATION_FULL_RANGE) {
		rkisp2_param_clear_bits(params, ISP3X_CPROC_CTRL,
					RKISP2_CIF_C_PROC_YOUT_FULL |
					RKISP2_CIF_C_PROC_COUT_FULL);
	} else {
		rkisp2_param_set_bits(params, ISP3X_CPROC_CTRL,
				      RKISP2_CIF_C_PROC_YOUT_FULL |
				      RKISP2_CIF_C_PROC_YIN_FULL |
				      RKISP2_CIF_C_PROC_COUT_FULL);
	}

	rkisp2_param_set_bits(params, ISP3X_CPROC_CTRL,
			      RKISP2_CIF_C_PROC_CTR_ENABLE);
}

static void rkisp2_params_ie(struct rkisp2_params *params,
			     union rkisp2_params_block block)
{
	const struct rkisp2_params_ie *arg = block.ie;
	u32 eff_ctrl;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_IMG_EFF_CTRL,
					RKISP2_CIF_IMG_EFF_CTRL_ENABLE);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	eff_ctrl = rkisp2_read(params->rkisp2, ISP3X_IMG_EFF_CTRL);
	eff_ctrl &= ~RKISP2_CIF_IMG_EFF_CTRL_MODE_MASK;

	if (params->quantization == V4L2_QUANTIZATION_FULL_RANGE)
		eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_YCBCR_FULL;

	switch (arg->effect) {
	case V4L2_COLORFX_SEPIA:
		eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_MODE_SEPIA;
		break;
	case V4L2_COLORFX_SET_CBCR:
		rkisp2_write(params->rkisp2, ISP3X_IMG_EFF_TINT, arg->eff_tint);
		eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_MODE_SEPIA;
		break;
	case V4L2_COLORFX_AQUA:
		eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_MODE_COLOR_SEL;
		rkisp2_write(params->rkisp2, ISP3X_IMG_EFF_COLOR_SEL,
			     arg->color_sel);
		break;
	case V4L2_COLORFX_EMBOSS:
		eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_MODE_EMBOSS;
		rkisp2_write(params->rkisp2, RKISP2_CIF_IMG_EFF_MAT_1,
			     arg->eff_mat[0]);
		rkisp2_write(params->rkisp2, RKISP2_CIF_IMG_EFF_MAT_2,
			     arg->eff_mat[1]);
		rkisp2_write(params->rkisp2, RKISP2_CIF_IMG_EFF_MAT_3,
			     arg->eff_mat[2]);
		break;
	case V4L2_COLORFX_SKETCH:
		eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_MODE_SKETCH;
		rkisp2_write(params->rkisp2, RKISP2_CIF_IMG_EFF_MAT_3,
			     arg->eff_mat[2]);
		rkisp2_write(params->rkisp2, RKISP2_CIF_IMG_EFF_MAT_4,
			     arg->eff_mat[3]);
		rkisp2_write(params->rkisp2, RKISP2_CIF_IMG_EFF_MAT_5,
			     arg->eff_mat[4]);
		break;
	case V4L2_COLORFX_BW:
		eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_MODE_BLACKWHITE;
		break;
	case V4L2_COLORFX_NEGATIVE:
		eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_MODE_NEGATIVE;
		break;
	default:
		break;
	}

	eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_ENABLE |
		    RKISP2_CIF_IMG_EFF_CTRL_CFG_UPD;
	rkisp2_write(params->rkisp2, ISP3X_IMG_EFF_CTRL, eff_ctrl);
}

static void rkisp2_params_cgc(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_cgc *arg = block.cgc;
	u32 val, cproc_ctrl, eff_ctrl;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		params->quantization = V4L2_QUANTIZATION_FULL_RANGE;
		rkisp2_param_clear_bits(params, ISP3X_ISP_CTRL0,
					ISP3X_SW_CGC_YUV_LIMIT |
					ISP3X_SW_CGC_RATIO_EN);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	params->quantization = arg->yuv_limit ? V4L2_QUANTIZATION_LIM_RANGE :
						V4L2_QUANTIZATION_FULL_RANGE;

	/*
	 * Vendor isp_cgc_config(): the CGC limit bit is always cleared and
	 * limited range is applied through CPROC instead ("cproc limit
	 * replace cgc limit config").
	 */
	val = rkisp2_read(params->rkisp2, ISP3X_ISP_CTRL0);
	val &= ~(ISP3X_SW_CGC_YUV_LIMIT | ISP3X_SW_CGC_RATIO_EN);
	if (arg->ratio_en)
		val |= ISP3X_SW_CGC_RATIO_EN;
	rkisp2_write(params->rkisp2, ISP3X_ISP_CTRL0, val);

	/*
	 * Limited range replaces CPROC_CTRL with enable plus Y-in full
	 * range, which turns CPROC on even without a CPROC block. Full range
	 * only adds the three full-range bits and keeps the enable as it is.
	 */
	cproc_ctrl = rkisp2_read(params->rkisp2, ISP3X_CPROC_CTRL);
	if (arg->yuv_limit)
		cproc_ctrl = RKISP2_CIF_C_PROC_CTR_ENABLE |
			     RKISP2_CIF_C_PROC_YIN_FULL;
	else
		cproc_ctrl |= RKISP2_CIF_C_PROC_YOUT_FULL |
			      RKISP2_CIF_C_PROC_YIN_FULL |
			      RKISP2_CIF_C_PROC_COUT_FULL;
	rkisp2_write(params->rkisp2, ISP3X_CPROC_CTRL, cproc_ctrl);

	eff_ctrl = rkisp2_read(params->rkisp2, ISP3X_IMG_EFF_CTRL);
	if (eff_ctrl & RKISP2_CIF_IMG_EFF_CTRL_ENABLE) {
		if (arg->yuv_limit)
			eff_ctrl &= ~RKISP2_CIF_IMG_EFF_CTRL_YCBCR_FULL;
		else
			eff_ctrl |= RKISP2_CIF_IMG_EFF_CTRL_YCBCR_FULL;
		rkisp2_write(params->rkisp2, ISP3X_IMG_EFF_CTRL, eff_ctrl);
	}
}

/* CNR_CTRL exgain bypass and the CNR_EXGAIN "use the global gain" bit. */
#define RKISP2_CNR_CTRL_EXGAIN_BYPASS	BIT(1)
#define RKISP2_CNR_EXGAIN_GLOBAL	BIT(15)
/*
 * CNR_CTRL bit 31 reads back set while CNR runs (RK3588), a hardware status
 * bit the driver never writes (see RKISP2_BAYNR_CTRL_STATUS). Vendor
 * modifies its software copy of CNR_CTRL, which never holds it, so a
 * read-modify-write of the hardware register drops it.
 */
#define RKISP2_CNR_CTRL_STATUS		BIT(31)

/*
 * CNR on with ISP3X_GAIN_CTRL off: CNR has to use its own global gain. This
 * is the tail of vendor __isp_isr_other_en(), which runs after
 * isp_gain_enable() for every params buffer. Here it runs after the CNR and
 * the gain handlers, the only two that change either enable bit, so the
 * result does not depend on the block order in the buffer.
 */
static void rkisp2_params_cnr_gain_fallback(struct rkisp2_params *params)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	u32 ctrl = rkisp2_read(rkisp2, ISP3X_CNR_CTRL);
	u32 exgain;

	if (!(ctrl & ISP3X_MODULE_EN) ||
	    (rkisp2_read(rkisp2, ISP3X_GAIN_CTRL) & ISP3X_MODULE_EN))
		return;

	rkisp2_write(rkisp2, ISP3X_CNR_CTRL,
		     (ctrl & ~RKISP2_CNR_CTRL_STATUS) |
		     RKISP2_CNR_CTRL_EXGAIN_BYPASS);
	exgain = rkisp2_read(rkisp2, ISP3X_CNR_EXGAIN) & 0x3ff;
	rkisp2_write(rkisp2, ISP3X_CNR_EXGAIN,
		     exgain | RKISP2_CNR_EXGAIN_GLOBAL);
}

static void rkisp2_params_gain(struct rkisp2_params *params,
			       union rkisp2_params_block block)
{
	const struct rkisp2_params_gain *arg = block.gain;
	u32 ctrl;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_write(params->rkisp2, ISP3X_GAIN_CTRL, 0);
		rkisp2_params_cnr_gain_fallback(params);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	rkisp2_write(params->rkisp2, ISP3X_GAIN_G0, arg->g0 & 0x3ffff);
	rkisp2_write(params->rkisp2, ISP3X_GAIN_G1_G2,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->g1, arg->g2));

	/*
	 * Keep only consumers whose module handler is in the driver and
	 * whose gain path is wired (see RKISP2_GAIN_SUPPORTED). Nothing
	 * outside the RKISP2_GAIN_* bits is ever set, so no bit the vendor
	 * uses for another module can come from userspace.
	 */
	ctrl = arg->consumers & RKISP2_GAIN_SUPPORTED;

	/*
	 * Vendor isp_gain_enable() refuses to enable gain while LDCH is on
	 * ("gain will affect ldch") and returns without writing GAIN_CTRL,
	 * whatever the consumers; its __isp_isr_other_en() still runs the CNR
	 * fallback.
	 */
	if (params->ldch_on || params->ldch_exp.arm ||
	    rkisp2_read(params->rkisp2, ISP3X_LDCH_STS) & ISP3X_MODULE_EN) {
		rkisp2_params_cnr_gain_fallback(params);
		return;
	}

	/*
	 * Vendor isp_gain_enable() adds the HDR merge bit while HDRMGE_CTRL
	 * is enabled; here that is the merge the HDRMGE block is running.
	 */
	if (params->hdrmge_on)
		ctrl |= RKISP2_GAIN_HDRMGE;
	if (ctrl)
		ctrl |= ISP3X_MODULE_EN;
	/*
	 * A vendor ISP30 stream reads GAIN_CTRL as 0x80000111: bit 31 is set
	 * on top of EN|BAY3D|LSC. It is unknown whether bit 31 is a writeable
	 * force-update or a read-only status (ISP3X_GAINSELF_UPD is bit 21),
	 * so it is not written here.
	 */
	rkisp2_write(params->rkisp2, ISP3X_GAIN_CTRL, ctrl);
	rkisp2_params_cnr_gain_fallback(params);
}

/*
 * DPCC. Vendor isp_dpcc_config() writes one value set to the three instances
 * (ISP3X_DPCC0/1/2_*, 0x100 apart), keeping each MODE enable bit, and
 * isp_dpcc_enable() then sets or clears that bit. This follows that, with two
 * differences. The block can address a subset of the instances
 * (rkisp2_params_dpcc.instances), and the bad-pixel table is written entry by
 * entry. Vendor writes BPT_ADDR and BPT_DATA once and writes the BP_CNT status
 * register, which is not done here.
 */
#define RKISP2_DPCC_REG(inst, reg) \
	((reg) + (inst) * (ISP3X_DPCC1_BASE - ISP3X_DPCC0_BASE))

static void rkisp2_params_dpcc_set(struct rkisp2_device *rkisp2,
				   unsigned int inst, unsigned int n,
				   const struct rkisp2_params_dpcc_set *s)
{
	/* Per set: METHODS_SET_n is 4 bytes apart, the five others 0x14. */
	const u32 line = RKISP2_DPCC_REG(inst, ISP3X_DPCC0_LINE_THRESH_1) +
			 n * (ISP3X_DPCC0_LINE_THRESH_2 - ISP3X_DPCC0_LINE_THRESH_1);

	rkisp2_write(rkisp2,
		     RKISP2_DPCC_REG(inst, ISP3X_DPCC0_METHODS_SET_1) + 4 * n,
		     (s->methods_rb & 0x3f) << 8 | (s->methods_g & 0x3f));
	rkisp2_write(rkisp2, line,
		     RKISP2_CIF_ISP_PACK_4BYTE(s->line_thr_g, s->line_thr_rb,
					       s->mindis_g, s->mindis_rb));
	rkisp2_write(rkisp2, line + 0x04,
		     RKISP2_CIF_ISP_PACK_4BYTE(s->line_mad_fac_g,
					       s->line_mad_fac_rb,
					       s->dis_scale_max,
					       s->dis_scale_min));
	rkisp2_write(rkisp2, line + 0x08,
		     RKISP2_CIF_ISP_PACK_4BYTE(s->pg_fac_g, s->pg_fac_rb, 0, 0));
	rkisp2_write(rkisp2, line + 0x0c,
		     RKISP2_CIF_ISP_PACK_4BYTE(s->rnd_thr_g, s->rnd_thr_rb, 0, 0));
	rkisp2_write(rkisp2, line + 0x10,
		     RKISP2_CIF_ISP_PACK_4BYTE(s->rg_fac_g, s->rg_fac_rb, 0, 0));
}

static void rkisp2_params_dpcc(struct rkisp2_params *params,
			       union rkisp2_params_block block)
{
	const struct rkisp2_params_dpcc *arg = block.dpcc;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int mask = arg->instances;
	unsigned int inst, i;
	u32 ro_lim, rnd_offs, val;

	if (mask & ~(BIT(RKISP2_DPCC_INSTANCES) - 1)) {
		dev_warn_ratelimited(rkisp2->dev, "dpcc: bad instances 0x%x\n",
				     mask);
		return;
	}
	if (!mask)
		mask = BIT(RKISP2_DPCC_INSTANCES) - 1;

	/* Disable clears only the module enable bit and keeps the config. */
	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		for (inst = 0; inst < RKISP2_DPCC_INSTANCES; inst++)
			if (mask & BIT(inst))
				rkisp2_param_clear_bits(params,
					RKISP2_DPCC_REG(inst, ISP3X_DPCC0_MODE),
					ISP3X_MODULE_EN);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	if (arg->bpt_count > RKISP2_DPCC_BPT_MAX) {
		dev_warn_ratelimited(rkisp2->dev, "dpcc: %u bad pixels, max %u\n",
				     arg->bpt_count, RKISP2_DPCC_BPT_MAX);
		return;
	}

	for (inst = 0; inst < RKISP2_DPCC_INSTANCES; inst++) {
		if (!(mask & BIT(inst)))
			continue;

		rkisp2_write(rkisp2,
			     RKISP2_DPCC_REG(inst, ISP3X_DPCC0_OUTPUT_MODE),
			     arg->output_mode & 0x7f);
		rkisp2_write(rkisp2,
			     RKISP2_DPCC_REG(inst, ISP3X_DPCC0_SET_USE),
			     arg->set_use & 0xf);

		ro_lim = 0;
		rnd_offs = 0;
		for (i = 0; i < 3; i++) {
			const struct rkisp2_params_dpcc_set *s = &arg->set[i];

			rkisp2_params_dpcc_set(rkisp2, inst, i, s);
			ro_lim |= ((s->ro_lim_rb & 3) << 2 |
				   (s->ro_lim_g & 3)) << (4 * i);
			rnd_offs |= ((s->rnd_offs_rb & 3) << 2 |
				     (s->rnd_offs_g & 3)) << (4 * i);
		}
		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_RO_LIMITS),
			     ro_lim);
		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_RND_OFFS),
			     rnd_offs);

		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_BPT_CTRL),
			     arg->bpt_ctrl & RKISP2_DPCC_BPT_MASK);
		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_BPT_NUMBER),
			     arg->bpt_count);
		for (i = 0; i < arg->bpt_count; i++) {
			rkisp2_write(rkisp2,
				     RKISP2_DPCC_REG(inst, ISP3X_DPCC0_BPT_ADDR), i);
			rkisp2_write(rkisp2,
				     RKISP2_DPCC_REG(inst, ISP3X_DPCC0_BPT_DATA),
				     RKISP2_CIF_ISP_PACK_2SHORT(arg->bp[i].h,
								arg->bp[i].v));
		}

		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_PDAF_EN),
			     arg->pdaf_en & 1);
		rkisp2_write(rkisp2,
			     RKISP2_DPCC_REG(inst, ISP3X_DPCC0_PDAF_POINT_EN),
			     arg->pdaf_point_en);
		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_PDAF_OFFSET),
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->pdaf_offset_x,
							arg->pdaf_offset_y));
		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_PDAF_WRAP),
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->pdaf_wrap_x,
							arg->pdaf_wrap_y));
		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_PDAF_SCOPE),
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->pdaf_wrap_x_num,
							arg->pdaf_wrap_y_num));
		for (i = 0; i < RKISP2_DPCC_PDAF_POINTS / 2; i++)
			rkisp2_write(rkisp2,
				     RKISP2_DPCC_REG(inst, ISP3X_DPCC0_PDAF_POINT_0) + 4 * i,
				     RKISP2_CIF_ISP_PACK_4BYTE(arg->point[2 * i].x,
							       arg->point[2 * i].y,
							       arg->point[2 * i + 1].x,
							       arg->point[2 * i + 1].y));
		rkisp2_write(rkisp2,
			     RKISP2_DPCC_REG(inst, ISP3X_DPCC0_PDAF_FORWARD_MED),
			     arg->pdaf_forward_med);

		/* MODE last: it carries the enable bit. */
		val = (arg->mode & (RKISP2_DPCC_MODE_STAGE1_EN |
				    RKISP2_DPCC_MODE_GRAYSCALE)) | ISP3X_MODULE_EN;
		rkisp2_write(rkisp2, RKISP2_DPCC_REG(inst, ISP3X_DPCC0_MODE), val);
	}
}

/*
 * GIC. Vendor isp_gic_config() writes DIFF_PARA1..4, NOISE_PARA1/2 and the
 * sigma curve (15 points in 8 registers, the last one half empty).
 * isp_gic_enable() writes the whole GIC_CONTROL (only bit 0 is used). Here
 * disable clears just that bit.
 */
static void rkisp2_params_gic(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_gic *arg = block.gic;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int i;
	u32 val;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_GIC_CONTROL,
					ISP3X_MODULE_EN);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	val = (arg->min_grad_thr_dark2 & 0x3ff) << 20 |
	      (arg->min_grad_thr_dark1 & 0x3ff) << 10 |
	      (arg->min_busy_thre & 0x3ff);
	rkisp2_write(rkisp2, ISP3X_GIC_DIFF_PARA1, val);

	val = (arg->dark_thre & 0x7ff) << 21 |
	      (arg->max_cor_v_both & 0x3ff) << 11 |
	      (arg->dark_thre_hi & 0x7ff);
	rkisp2_write(rkisp2, ISP3X_GIC_DIFF_PARA2, val);

	val = (arg->kgrad2_dark & 0xf) << 28 |
	      (arg->kgrad1_dark & 0xf) << 24 |
	      (arg->strength_global_fix & 0xff) << 16 |
	      (arg->dark_thre_step & 0xf) << 12 |
	      (arg->kgrad2 & 0xf) << 8 |
	      (arg->kgrad1 & 0xf) << 4 |
	      (arg->gb_thre & 0xf);
	rkisp2_write(rkisp2, ISP3X_GIC_DIFF_PARA3, val);

	val = (arg->max_cor_v & 0x3ff) << 20 |
	      (arg->min_grad_thr2 & 0x3ff) << 10 |
	      (arg->min_grad_thr1 & 0x3ff);
	rkisp2_write(rkisp2, ISP3X_GIC_DIFF_PARA4, val);

	val = (arg->gr_ratio & 0x3) << 28 |
	      (arg->noise_scale & 0x7f) << 12 |
	      (arg->noise_base & 0xfff);
	rkisp2_write(rkisp2, ISP3X_GIC_NOISE_PARA1, val);
	rkisp2_write(rkisp2, ISP3X_GIC_NOISE_PARA2, arg->diff_clip);

	for (i = 0; i < RKISP2_GIC_SIGMA_Y_NUM / 2; i++)
		rkisp2_write(rkisp2, ISP3X_GIC_SIGMA_VALUE0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->sigma_y[2 * i],
							arg->sigma_y[2 * i + 1]));
	rkisp2_write(rkisp2, ISP3X_GIC_SIGMA_VALUE0 + 4 * i,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->sigma_y[2 * i], 0));

	rkisp2_param_set_bits(params, ISP3X_GIC_CONTROL, ISP3X_MODULE_EN);
}

/*
 * While BAYNR, YNR, CNR or SHARP runs, its control register reads back with
 * hardware status bits the driver never writes (RK3588 board readback:
 * BAYNR bits 31 and 30, YNR and CNR bit 31, SHARP bit 30; vendor names
 * YNR's ISP3X_YNR_EN_SHD, and DPCC/MPFBC/LDCV use the same WORKING bit 30,
 * EN_SHD bit 31 layout). Vendor's enable functions for these four modify
 * their software copy (isp3_param_read_cache()), which never holds them, so
 * a read-modify-write of the hardware register here drops them first
 * instead of writing them back.
 */
#define RKISP2_BAYNR_CTRL_STATUS	GENMASK(31, 30)

/*
 * Bayer 2DNR. Vendor isp_baynr_config() keeps the CTRL enable bit, writes
 * the mode bits and the coefficients, and isp_baynr_enable() then sets or
 * clears ISP3X_MODULE_EN. Enable here writes CTRL once with the bit set.
 */
static void rkisp2_params_baynr(struct rkisp2_params *params,
				union rkisp2_params_block block)
{
	const struct rkisp2_params_baynr *arg = block.baynr;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int i;
	u32 val;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_BAYNR_CTRL,
					ISP3X_MODULE_EN |
					RKISP2_BAYNR_CTRL_STATUS);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	rkisp2_write(rkisp2, ISP3X_BAYNR_DGAIN0,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->dgain[0], arg->dgain[1]));
	rkisp2_write(rkisp2, ISP3X_BAYNR_DGAIN1, arg->dgain[2]);
	rkisp2_write(rkisp2, ISP3X_BAYNR_PIXDIFF, arg->pix_diff);
	rkisp2_write(rkisp2, ISP3X_BAYNR_THLD,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->softthld, arg->diff_thld));
	rkisp2_write(rkisp2, ISP3X_BAYNR_W1_STRENG,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->reg_w1,
						arg->bltflt_streng));

	for (i = 0; i < RKISP2_BAYNR_XY_NUM / 2; i++) {
		rkisp2_write(rkisp2, ISP3X_BAYNR_SIGMAX01 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->sigma_x[2 * i],
							arg->sigma_x[2 * i + 1]));
		rkisp2_write(rkisp2, ISP3X_BAYNR_SIGMAY01 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->sigma_y[2 * i],
							arg->sigma_y[2 * i + 1]));
	}

	val = (arg->weit_d[2] & 0x3ff) << 20 |
	      (arg->weit_d[1] & 0x3ff) << 10 |
	      (arg->weit_d[0] & 0x3ff);
	rkisp2_write(rkisp2, ISP3X_BAYNR_WRIT_D, val);
	rkisp2_write(rkisp2, ISP3X_BAYNR_LG_OFF,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->lg2_off, arg->lg2_lgoff));
	rkisp2_write(rkisp2, ISP3X_BAYNR_DAT_MAX, arg->dat_max & 0xfffff);

	val = (arg->lg2_mode & 0x3) << 12 |
	      (arg->gauss_en & 0x1) << 8 |
	      (arg->log_bypass & 0x1) << 4 |
	      ISP3X_MODULE_EN;
	rkisp2_write(rkisp2, ISP3X_BAYNR_CTRL, val);
}

/*
 * YNR. Vendor isp_ynr_config() writes GLOBAL_CTRL (keeping the enable bit)
 * and the coefficients, and isp_ynr_enable() sets the enable bit and, when
 * the module was off, the first-frame bit in ISP_CTRL1. Disable clears only
 * the enable bit.
 *
 * The radial center x is a frame coordinate. In unite mode the right core
 * sees the frame from rkisp2_unite_split() - RKISP2_UNITE_EXTEND_PIXEL on,
 * so it gets x minus that (rkaiq's Isp3xSplitAynrParams() does the same
 * for the frame center). A center left of that column is clamped to 0.
 */
static void rkisp2_params_ynr(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_ynr *arg = block.ynr;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	u32 val, center_h, right_h, start;
	unsigned int i;
	bool was_on;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_YNR_GLOBAL_CTRL,
					ISP3X_MODULE_EN | ISP3X_YNR_EN_SHD);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	was_on = rkisp2_read(rkisp2, ISP3X_YNR_GLOBAL_CTRL) & ISP3X_MODULE_EN;

	rkisp2_write(rkisp2, ISP3X_YNR_RNR_MAX_R,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->rnr_max_r,
						arg->local_gainscale));

	center_h = arg->rnr_center_h;
	if (rkisp2_is_unite(rkisp2)) {
		start = rkisp2_unite_split(rkisp2->resizer_devs[0].sink_size.width) -
			RKISP2_UNITE_EXTEND_PIXEL;
		right_h = center_h > start ? center_h - start : 0;
		rkisp2_write_split(rkisp2, ISP3X_YNR_RNR_CENTER_COOR,
				   RKISP2_CIF_ISP_PACK_2SHORT(center_h,
							      arg->rnr_center_v),
				   RKISP2_CIF_ISP_PACK_2SHORT(right_h,
							      arg->rnr_center_v));
	} else {
		rkisp2_write(rkisp2, ISP3X_YNR_RNR_CENTER_COOR,
			     RKISP2_CIF_ISP_PACK_2SHORT(center_h,
							arg->rnr_center_v));
	}

	rkisp2_write(rkisp2, ISP3X_YNR_LOCAL_GAIN_CTRL,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->localgain_adj_thresh,
						arg->localgain_adj));
	rkisp2_write(rkisp2, ISP3X_YNR_LOWNR_CTRL0,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->low_bf_inv[0],
						arg->low_bf_inv[1]));
	rkisp2_write(rkisp2, ISP3X_YNR_LOWNR_CTRL1,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->low_thred_adj,
						arg->low_peak_supress));
	rkisp2_write(rkisp2, ISP3X_YNR_LOWNR_CTRL2,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->low_edge_adj_thresh,
						arg->low_dist_adj));
	rkisp2_write(rkisp2, ISP3X_YNR_LOWNR_CTRL3,
		     (u32)arg->low_bi_weight << 24 |
		     (u32)arg->low_weight << 16 |
		     arg->low_center_weight);
	rkisp2_write(rkisp2, ISP3X_YNR_HIGHNR_CTRL0,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->high_thred_adj,
						arg->hi_min_adj));
	rkisp2_write(rkisp2, ISP3X_YNR_HIGHNR_CTRL1,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->hi_edge_thed,
						arg->high_retain_weight));
	rkisp2_write(rkisp2, ISP3X_YNR_HIGHNR_BASE_FILTER_WEIGHT,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->base_filter_weight[0],
					       arg->base_filter_weight[1],
					       arg->base_filter_weight[2], 0));
	rkisp2_write(rkisp2, ISP3X_YNR_LOWNR_CTRL4,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->lbf_weight_thres,
						arg->frame_full_size));
	rkisp2_write(rkisp2, ISP3X_YNR_GAUSS1_COEFF,
		     (u32)arg->low_gauss1_coeff2 << 16 |
		     arg->low_gauss1_coeff1 << 8 |
		     arg->low_gauss1_coeff0);
	rkisp2_write(rkisp2, ISP3X_YNR_GAUSS2_COEFF,
		     (u32)arg->low_gauss2_coeff2 << 16 |
		     arg->low_gauss2_coeff1 << 8 |
		     arg->low_gauss2_coeff0);
	rkisp2_write(rkisp2, ISP3X_YNR_DIRECTION_W_0_3,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->direction_weight[0],
					       arg->direction_weight[1],
					       arg->direction_weight[2],
					       arg->direction_weight[3]));
	rkisp2_write(rkisp2, ISP3X_YNR_DIRECTION_W_4_7,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->direction_weight[4],
					       arg->direction_weight[5],
					       arg->direction_weight[6],
					       arg->direction_weight[7]));

	/* 17 points: two per register, the last register half used. */
	for (i = 0; i < RKISP2_YNR_XY_NUM / 2; i++) {
		rkisp2_write(rkisp2, ISP3X_YNR_SGM_DX_0_1 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->luma_points_x[2 * i],
							arg->luma_points_x[2 * i + 1]));
		rkisp2_write(rkisp2, ISP3X_YNR_LSGM_Y_0_1 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->lsgm_y[2 * i],
							arg->lsgm_y[2 * i + 1]));
		rkisp2_write(rkisp2, ISP3X_YNR_HSGM_Y_0_1 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->hsgm_y[2 * i],
							arg->hsgm_y[2 * i + 1]));
	}
	rkisp2_write(rkisp2, ISP3X_YNR_SGM_DX_0_1 + 4 * i,
		     arg->luma_points_x[2 * i]);
	rkisp2_write(rkisp2, ISP3X_YNR_LSGM_Y_0_1 + 4 * i, arg->lsgm_y[2 * i]);
	rkisp2_write(rkisp2, ISP3X_YNR_HSGM_Y_0_1 + 4 * i, arg->hsgm_y[2 * i]);

	/* 17 strengths: four per register, the last register has one. */
	for (i = 0; i < RKISP2_YNR_XY_NUM / 4; i++)
		rkisp2_write(rkisp2, ISP3X_YNR_RNR_STRENGTH03 + 4 * i,
			     RKISP2_CIF_ISP_PACK_4BYTE(arg->rnr_strength[4 * i],
						       arg->rnr_strength[4 * i + 1],
						       arg->rnr_strength[4 * i + 2],
						       arg->rnr_strength[4 * i + 3]));
	rkisp2_write(rkisp2, ISP3X_YNR_RNR_STRENGTH03 + 4 * i,
		     arg->rnr_strength[4 * i]);

	val = (arg->rnr_en & 0x1) << 26 |
	      (arg->thumb_mix_cur_en & 0x1) << 24 |
	      (arg->global_gain_alpha & 0xf) << 20 |
	      (arg->global_gain & 0x3ff) << 8 |
	      (arg->flt1x1_bypass_sel & 0x3) << 6 |
	      (arg->sft5x5_bypass & 0x1) << 5 |
	      (arg->flt1x1_bypass & 0x1) << 4 |
	      (arg->lgft3x3_bypass & 0x1) << 3 |
	      (arg->lbft5x5_bypass & 0x1) << 2 |
	      (arg->bft3x3_bypass & 0x1) << 1 |
	      ISP3X_MODULE_EN;
	rkisp2_write(rkisp2, ISP3X_YNR_GLOBAL_CTRL, val);

	if (!was_on)
		rkisp2_param_set_bits(params, ISP3X_ISP_CTRL1,
				      ISP3X_YNR_FST_FRAME);
}

/*
 * CNR. Vendor isp_cnr_config() writes CTRL (keeping the enable bit), EXGAIN
 * and the coefficients, isp_cnr_enable() sets the enable bit and, when the
 * module was off, the first-frame bit in ISP_CTRL1. With gain off, CNR is
 * then switched to its global gain (rkisp2_params_cnr_gain_fallback()).
 * Disable clears only the enable bit.
 */
static void rkisp2_params_cnr(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_cnr *arg = block.cnr;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int i;
	bool was_on;
	u32 val;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_CNR_CTRL,
					ISP3X_MODULE_EN | RKISP2_CNR_CTRL_STATUS);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	was_on = rkisp2_read(rkisp2, ISP3X_CNR_CTRL) & ISP3X_MODULE_EN;

	val = (arg->global_gain & 0x3ff) |
	      (arg->global_gain_alpha & 0xf) << 12;
	rkisp2_write(rkisp2, ISP3X_CNR_EXGAIN, val);
	rkisp2_write(rkisp2, ISP3X_CNR_GAIN_PARA,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->gain_1sigma,
					       arg->gain_offset,
					       arg->gain_iso, 0));
	rkisp2_write(rkisp2, ISP3X_CNR_GAIN_UV_PARA,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->gain_uvgain[0],
					       arg->gain_uvgain[1], 0, 0));
	rkisp2_write(rkisp2, ISP3X_CNR_LMED3, arg->lmed3_alpha);
	rkisp2_write(rkisp2, ISP3X_CNR_LBF5_GAIN,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->lbf5_gain_c,
					       arg->lbf5_gain_y, 0, 0));
	rkisp2_write(rkisp2, ISP3X_CNR_LBF5_WEITD0_3,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->lbf5_weit_d[0],
					       arg->lbf5_weit_d[1],
					       arg->lbf5_weit_d[2],
					       arg->lbf5_weit_d[3]));
	rkisp2_write(rkisp2, ISP3X_CNR_LBF5_WEITD4, arg->lbf5_weit_d[4]);
	rkisp2_write(rkisp2, ISP3X_CNR_HMED3, arg->hmed3_alpha);
	rkisp2_write(rkisp2, ISP3X_CNR_HBF5,
		     (u32)arg->hbf5_weit_src << 24 |
		     (u32)arg->hbf5_min_wgt << 16 |
		     arg->hbf5_sigma);
	rkisp2_write(rkisp2, ISP3X_CNR_LBF3,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->lbf3_sigma,
						arg->lbf5_weit_src));

	/* 13 points: four per register, the last register has one. */
	for (i = 0; i < RKISP2_CNR_SIGMA_Y_NUM / 4; i++)
		rkisp2_write(rkisp2, ISP3X_CNR_SIGMA0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_4BYTE(arg->sigma_y[4 * i],
						       arg->sigma_y[4 * i + 1],
						       arg->sigma_y[4 * i + 2],
						       arg->sigma_y[4 * i + 3]));
	rkisp2_write(rkisp2, ISP3X_CNR_SIGMA0 + 4 * i, arg->sigma_y[4 * i]);

	val = (arg->thumb_mix_cur_en & 0x1) << 4 |
	      (arg->lq_bila_bypass & 0x1) << 3 |
	      (arg->hq_bila_bypass & 0x1) << 2 |
	      (arg->exgain_bypass & 0x1) << 1 |
	      ISP3X_MODULE_EN;
	rkisp2_write(rkisp2, ISP3X_CNR_CTRL, val);

	if (!was_on)
		rkisp2_param_set_bits(params, ISP3X_ISP_CTRL1,
				      ISP3X_CNR_FST_FRAME);

	rkisp2_params_cnr_gain_fallback(params);
}

/* Three 10-bit values per register, the way vendor packs the 8-entry curves. */
static u32 rkisp2_params_pack_10x3(u16 a, u16 b, u16 c)
{
	return (c & 0x3ff) << 20 | (b & 0x3ff) << 10 | (a & 0x3ff);
}

/*
 * Write one 8-entry curve of 10-bit values into three registers (3, 3, 2),
 * as vendor isp_sharp_config() does.
 */
static void rkisp2_params_sharp_curve(struct rkisp2_device *rkisp2, u32 reg,
				      const __u16 *v)
{
	rkisp2_write(rkisp2, reg, rkisp2_params_pack_10x3(v[0], v[1], v[2]));
	rkisp2_write(rkisp2, reg + 4, rkisp2_params_pack_10x3(v[3], v[4], v[5]));
	rkisp2_write(rkisp2, reg + 8, rkisp2_params_pack_10x3(v[6], v[7], 0));
}

/*
 * SHARP_EN bit 30 reads back set while SHARP runs (RK3588), a hardware
 * status bit the driver never writes (see RKISP2_BAYNR_CTRL_STATUS).
 */
#define RKISP2_SHARP_EN_STATUS		BIT(30)

/*
 * Sharpen. Vendor isp_sharp_config() writes SHARP_EN (keeping the enable
 * bit) and the coefficients; isp_sharp_enable() sets or clears the enable
 * bit. Disable clears only that bit (and the status bit, which is never
 * written).
 */
static void rkisp2_params_sharp(struct rkisp2_params *params,
				union rkisp2_params_block block)
{
	const struct rkisp2_params_sharp *arg = block.sharp;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int i;
	u32 val;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_SHARP_EN,
					ISP3X_MODULE_EN | RKISP2_SHARP_EN_STATUS);
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	rkisp2_write(rkisp2, ISP3X_SHARP_RATIO,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->pbf_ratio, arg->gaus_ratio,
					       arg->bf_ratio, arg->sharp_ratio));

	val = 0;
	for (i = 0; i < RKISP2_SHARP_X_NUM; i++)
		val |= (arg->luma_dx[i] & 0xf) << (4 * i);
	rkisp2_write(rkisp2, ISP3X_SHARP_LUMA_DX, val);

	rkisp2_params_sharp_curve(rkisp2, ISP3X_SHARP_PBF_SIGMA_INV_0,
				  arg->pbf_sigma_inv);
	rkisp2_params_sharp_curve(rkisp2, ISP3X_SHARP_BF_SIGMA_INV_0,
				  arg->bf_sigma_inv);
	rkisp2_write(rkisp2, ISP3X_SHARP_SIGMA_SHIFT,
		     (arg->bf_sigma_shift & 0xf) << 4 |
		     (arg->pbf_sigma_shift & 0xf));
	rkisp2_params_sharp_curve(rkisp2, ISP3X_SHARP_EHF_TH_0, arg->ehf_th);
	rkisp2_params_sharp_curve(rkisp2, ISP3X_SHARP_CLIP_HF_0, arg->clip_hf);

	rkisp2_write(rkisp2, ISP3X_SHARP_PBF_COEF,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->pbf_coef[0], arg->pbf_coef[1],
					       arg->pbf_coef[2], 0));
	rkisp2_write(rkisp2, ISP3X_SHARP_BF_COEF,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->bf_coef[0], arg->bf_coef[1],
					       arg->bf_coef[2], 0));
	rkisp2_write(rkisp2, ISP3X_SHARP_GAUS_COEF0,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->gaus_coef[0], arg->gaus_coef[1],
					       arg->gaus_coef[2], 0));
	rkisp2_write(rkisp2, ISP3X_SHARP_GAUS_COEF1,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->gaus_coef[3], arg->gaus_coef[4],
					       arg->gaus_coef[5], 0));

	val = (arg->bypass & 0x1) << 1 |
	      (arg->center_mode & 0x1) << 2 |
	      (arg->exgain_bypass & 0x1) << 3 |
	      ISP3X_MODULE_EN;
	rkisp2_write(rkisp2, ISP3X_SHARP_EN, val);
}

/* A 17-point curve of 16-bit values: two per register, the last half used. */
static void rkisp2_params_curve17(struct rkisp2_device *rkisp2, u32 reg,
				  const __u16 *v)
{
	unsigned int i;

	for (i = 0; i < 8; i++)
		rkisp2_write(rkisp2, reg + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(v[2 * i], v[2 * i + 1]));
	rkisp2_write(rkisp2, reg + 4 * i, v[2 * i]);
}

/*
 * DRC. Vendor isp_hdrdrc_config() writes the coefficients and curves;
 * isp_hdrdrc_enable() sets the CTRL0 enable bit and ISP3X_ADRC_FST_FRAME
 * when the module was off, and on disable (when it was on) writes CTRL0 = 0
 * and clears the DRC bit of ISP3X_GAIN_CTRL. No statistics or temporal
 * write-back here (phase 4).
 */
static void rkisp2_params_drc(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_drc *arg = block.drc;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	u32 val;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		if (rkisp2_read(rkisp2, ISP3X_DRC_CTRL0) & ISP3X_MODULE_EN) {
			rkisp2_write(rkisp2, ISP3X_DRC_CTRL0, 0);
			rkisp2_param_clear_bits(params, ISP3X_GAIN_CTRL,
						RKISP2_GAIN_DRC);
		}
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	val = (arg->offset_pow2 & 0xf) << 28 |
	      (arg->compres_scl & 0x1fff) << 14 |
	      (arg->position & 0x3fff);
	rkisp2_write(rkisp2, ISP3X_DRC_CTRL1, val);

	val = (u32)arg->delta_scalein << 24 |
	      (arg->hpdetail_ratio & 0xfff) << 12 |
	      (arg->lpdetail_ratio & 0xfff);
	rkisp2_write(rkisp2, ISP3X_DRC_LPRATIO, val);

	rkisp2_write(rkisp2, ISP3X_DRC_EXPLRATIO,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->bilat_wt_off, 0,
					       arg->weipre_frame,
					       arg->weicur_pix));

	val = (u32)arg->force_sgm_inv0 << 16 |
	      arg->motion_scl << 8 |
	      arg->edge_scl;
	rkisp2_write(rkisp2, ISP3X_DRC_SIGMA, val);

	rkisp2_write(rkisp2, ISP3X_DRC_SPACESGM,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->space_sgm_inv0,
						arg->space_sgm_inv1));
	rkisp2_write(rkisp2, ISP3X_DRC_RANESGM,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->range_sgm_inv0,
						arg->range_sgm_inv1));

	val = (arg->weig_bilat & 0x1f) |
	      (arg->weig_maxl & 0x1f) << 8 |
	      (arg->bilat_soft_thd & 0x3fff) << 16;
	if (arg->enable_soft_thd)
		val |= BIT(31);
	rkisp2_write(rkisp2, ISP3X_DRC_BILAT, val);

	rkisp2_params_curve17(rkisp2, ISP3X_DRC_GAIN_Y0, arg->gain_y);
	rkisp2_params_curve17(rkisp2, ISP3X_DRC_COMPRES_Y0, arg->compres_y);
	rkisp2_params_curve17(rkisp2, ISP3X_DRC_SCALE_Y0, arg->scale_y);

	rkisp2_write(rkisp2, ISP3X_DRC_IIRWG_GAIN,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->min_ogain, arg->iir_weight));

	val = rkisp2_read(rkisp2, ISP3X_DRC_CTRL0);
	if (!(val & ISP3X_MODULE_EN)) {
		rkisp2_write(rkisp2, ISP3X_DRC_CTRL0, val | ISP3X_MODULE_EN);
		rkisp2_param_set_bits(params, ISP3X_ISP_CTRL1,
				      ISP3X_ADRC_FST_FRAME);
	}
}

/*
 * Dehaze. Vendor isp_dhaz_config() rebuilds DHAZ_CTRL from the enable bit
 * and the feature bits and writes the coefficients; isp_dhaz_enable() then
 * sets the enable and self force update bits and ISP3X_DHAZ_FST_FRAME when
 * the module was off, or on disable clears the enable and the dehaze bit of
 * ISP3X_GAIN_CTRL. In unite mode an enabled module also gets the force
 * update bit on every write. CTRL is written once here with the end value.
 *
 * Soft write-back (vendor soft_wr_en): only with the block's soft_wr_en,
 * DHAZ_CTRL bit 25 is set and ADT_WR0/1 and HIST_WR0..21 get the values
 * the block carries, exactly as vendor writes them. It was forced off in
 * phase 2 because userspace had no source for those values. The
 * RKISP2_STATS_BLOCK_DHAZ stats block (rkisp2_stats_get_dhaz()) now gives
 * it the hardware's own histogram IIR and adaptive values of an earlier
 * frame, so the loop can be closed in userspace as vendor's rkaiq does.
 * The driver keeps no copy: a block without soft_wr_en writes none of it.
 *
 * The enable also turns the dehaze stats block on (RKISP2_MEAS_DHAZ), the
 * disable off.
 */
static void rkisp2_params_dhaz(struct rkisp2_params *params,
			       union rkisp2_params_block block)
{
	const struct rkisp2_params_dhaz *arg = block.dhaz;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int i;
	bool was_on;
	u32 ctrl, val;

	ctrl = rkisp2_read(rkisp2, ISP3X_DHAZ_CTRL);

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		if (ctrl & ISP3X_DHAZ_ENMUX) {
			rkisp2_write(rkisp2, ISP3X_DHAZ_CTRL,
				     ctrl & ~ISP3X_DHAZ_ENMUX);
			rkisp2_param_clear_bits(params, ISP3X_GAIN_CTRL,
						RKISP2_GAIN_DHAZ);
		}
		params->meas_stats &= ~RKISP2_MEAS_DHAZ;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	was_on = ctrl & ISP3X_DHAZ_ENMUX;

	if (arg->soft_wr_en & 1) {
		rkisp2_write(rkisp2, ISP3X_DHAZ_ADT_WR0,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->adp_wt_wr,
							arg->adp_air_wr));
		rkisp2_write(rkisp2, ISP3X_DHAZ_ADT_WR1,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->adp_tmax_wr,
							arg->adp_gratio_wr));
		/* 64 samples, three per register: 21 full registers and one */
		for (i = 0; i < RKISP2_DHAZ_HIST_WR_NUM / 3; i++)
			rkisp2_write(rkisp2, ISP3X_DHAZ_HIST_WR0 + 4 * i,
				     rkisp2_params_pack_10x3(arg->hist_wr[3 * i],
							     arg->hist_wr[3 * i + 1],
							     arg->hist_wr[3 * i + 2]));
		rkisp2_write(rkisp2, ISP3X_DHAZ_HIST_WR0 + 4 * i,
			     arg->hist_wr[3 * i] & 0x3ff);
	}

	rkisp2_write(rkisp2, ISP3X_DHAZ_ADP0,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->dc_min_th, arg->dc_max_th,
					       arg->yhist_th, arg->yblk_th));
	rkisp2_write(rkisp2, ISP3X_DHAZ_ADP1,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->bright_min, arg->bright_max,
					       arg->wt_max, 0));
	rkisp2_write(rkisp2, ISP3X_DHAZ_ADP2,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->air_min, arg->air_max,
					       arg->dark_th, arg->tmax_base));
	rkisp2_write(rkisp2, ISP3X_DHAZ_ADP_TMAX,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->tmax_off, arg->tmax_max));
	rkisp2_write(rkisp2, ISP3X_DHAZ_ADP_HIST0,
		     (u32)arg->hist_min << 16 |
		     arg->hist_th_off << 8 |
		     (arg->hist_k & 0x1f));
	rkisp2_write(rkisp2, ISP3X_DHAZ_ADP_HIST1,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->hist_scale, arg->hist_gratio));
	rkisp2_write(rkisp2, ISP3X_DHAZ_ENHANCE,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->enhance_chroma,
						arg->enhance_value));
	rkisp2_write(rkisp2, ISP3X_DHAZ_IIR0,
		     (arg->iir_wt_sigma & 0x7ff) << 16 |
		     arg->iir_sigma << 8 |
		     (arg->stab_fnum & 0x1f));
	rkisp2_write(rkisp2, ISP3X_DHAZ_IIR1,
		     (arg->iir_pre_wet & 0xf) << 24 |
		     (arg->iir_tmax_sigma & 0x7ff) << 8 |
		     arg->iir_air_sigma);
	rkisp2_write(rkisp2, ISP3X_DHAZ_SOFT_CFG0,
		     (arg->cfg_wt & 0x1ff) << 16 |
		     arg->cfg_air << 8 |
		     arg->cfg_alpha);
	rkisp2_write(rkisp2, ISP3X_DHAZ_SOFT_CFG1,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->cfg_tmax, arg->cfg_gratio));
	rkisp2_write(rkisp2, ISP3X_DHAZ_BF_SIGMA,
		     (arg->range_sima & 0x1ff) << 16 |
		     arg->space_sigma_pre << 8 |
		     arg->space_sigma_cur);
	rkisp2_write(rkisp2, ISP3X_DHAZ_BF_WET,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->bf_weight, arg->dc_weitcur));

	rkisp2_params_curve17(rkisp2, ISP3X_DHAZ_ENH_CURVE0, arg->enh_curve);

	rkisp2_write(rkisp2, ISP3X_DHAZ_GAUS,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->gaus_h[0], arg->gaus_h[1],
					       arg->gaus_h[2], 0));

	/* 15 indices: four per register, the last register has three. */
	for (i = 0; i < RKISP2_DHAZ_SIGMA_IDX_NUM / 4; i++)
		rkisp2_write(rkisp2, ISP3X_DHAZ_GAIN_IDX0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_4BYTE(arg->sigma_idx[4 * i],
						       arg->sigma_idx[4 * i + 1],
						       arg->sigma_idx[4 * i + 2],
						       arg->sigma_idx[4 * i + 3]));
	rkisp2_write(rkisp2, ISP3X_DHAZ_GAIN_IDX0 + 4 * i,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->sigma_idx[4 * i],
					       arg->sigma_idx[4 * i + 1],
					       arg->sigma_idx[4 * i + 2], 0));

	rkisp2_params_curve17(rkisp2, ISP3X_DHAZ_GAIN_LUT0, arg->sigma_lut);

	val = (arg->enhance_en & 0x1) << 20 |
	      (arg->air_lc_en & 0x1) << 16 |
	      (arg->hpara_en & 0x1) << 12 |
	      (arg->hist_en & 0x1) << 8 |
	      (arg->dc_en & 0x1) << 4 |
	      (arg->round_en & 0x1) << 26 |
	      ISP3X_DHAZ_ENMUX;
	if (arg->soft_wr_en & 1)
		val |= ISP3X_DHAZ_SOFT_WR_EN;
	if (!was_on || rkisp2_is_unite(rkisp2))
		val |= ISP3X_DHAZ_SELF_FORCE_UPD;
	rkisp2_write(rkisp2, ISP3X_DHAZ_CTRL, val);

	if (!was_on)
		rkisp2_param_set_bits(params, ISP3X_ISP_CTRL1,
				      ISP3X_DHAZ_FST_FRAME);
	params->meas_stats |= RKISP2_MEAS_DHAZ;
}

/*
 * 3D LUT. Vendor isp_3dlut_config() packs the samples into the next of two
 * DMA buffers (blue in bits 9:0, green in 21:10, red in 31:22), points
 * MI_LUT_3D_RD_BASE at it with the size in words, and keeps only the
 * 3DLUT_CTRL enable bit, setting the update bit when the module is on;
 * isp_3dlut_enable() sets the enable and update bits, or on disable (when
 * on) clears both and the 3D LUT bit of ISP3X_GAIN_CTRL. The end state of
 * enable is CTRL = enable, UPDATE bit 0 set, which is written here.
 *
 * Vendor has one buffer pair per core with the same contents. Both cores
 * read the same buffer here (rkisp2_write() mirrors the base), which is the
 * same table.
 */
static void rkisp2_params_3dlut(struct rkisp2_params *params,
				union rkisp2_params_block block)
{
	const struct rkisp2_params_3dlut *arg = block.lut3d;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_params_lut3d_buf *buf;
	unsigned int i;
	u32 *data;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		if (rkisp2_read(rkisp2, ISP3X_3DLUT_CTRL) & ISP3X_3DLUT_EN) {
			rkisp2_param_clear_bits(params, ISP3X_3DLUT_CTRL,
						ISP3X_3DLUT_EN);
			rkisp2_param_clear_bits(params, ISP3X_3DLUT_UPDATE,
						BIT(0));
			rkisp2_param_clear_bits(params, ISP3X_GAIN_CTRL,
						RKISP2_GAIN_3DLUT);
		}
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	buf = &params->lut3d[params->lut3d_idx];
	if (!buf->vaddr) {
		dev_warn_ratelimited(rkisp2->dev, "3dlut: no LUT buffer\n");
		return;
	}
	params->lut3d_idx = (params->lut3d_idx + 1) % RKISP2_PARAMS_LUT3D_BUFS;

	data = buf->vaddr;
	for (i = 0; i < RKISP2_3DLUT_SAMPLES; i++)
		data[i] = (arg->lut[i].b & 0x3ff) |
			  (arg->lut[i].g & 0xfff) << 10 |
			  (u32)(arg->lut[i].r & 0x3ff) << 22;

	/* Coherent memory: writel() orders the table before the base write. */
	rkisp2_write(rkisp2, ISP3X_MI_LUT_3D_RD_BASE, buf->dma);
	rkisp2_write(rkisp2, ISP3X_MI_LUT_3D_RD_WSIZE, RKISP2_3DLUT_SAMPLES);

	rkisp2_write(rkisp2, ISP3X_3DLUT_CTRL, ISP3X_3DLUT_EN);
	rkisp2_param_set_bits(params, ISP3X_3DLUT_UPDATE, BIT(0));
}

/*
 * Bit 31 of the measurement engines' CTRL registers (RAWAWB, RAWAE_BIG*,
 * RAWAF) is the measure-done flag, set by the hardware and cleared by
 * writing it back (the stats ISR does that). Vendor's enable paths clear
 * it (ISP3X_REG_WR_MASK) before writing CTRL, so a read-modify-write here
 * never writes back a done flag the params path did not see.
 */
#define RKISP2_MEAS_CTRL_DONE		BIT(31)

/*
 * RAWAE_BIG*_CTRL bits the hardware sets that no handler writes (Phase 3
 * board run): bit 30 reads 1 even before any enable and survives a write
 * of 0, and bit 3 reads 1 together with the done flag. Vendor names
 * neither (only EN, WND0_NUM and WND1-4_EN, regs_v3x.h). The read-modify-
 * write paths drop them with the done flag so they never write back a
 * value read from the hardware, as vendor's register cache (unite mode)
 * and its config path never do.
 */
#define RKISP2_RAWAE_BIG_CTRL_STATUS	(RKISP2_MEAS_CTRL_DONE | BIT(30) | BIT(3))

/* One measurement window for one core: rkisp2_unite_window() in unite mode. */
static void rkisp2_params_meas_window(struct rkisp2_device *rkisp2,
				      unsigned int core,
				      const struct rkisp2_isp_window *win,
				      u32 *h_offs, u32 *h_size)
{
	*h_offs = win->h_offs;
	*h_size = win->h_size;
	if (rkisp2_is_unite(rkisp2))
		rkisp2_unite_window(core, win->h_size, win->h_offs, h_size,
				    h_offs);
}

/*
 * Full ISP30 AWB: vendor isp_rawawb_config() then isp_rawawb_enable().
 * Config keeps the CTRL enable bit and enable sets it, so ENABLE here
 * writes CTRL once with the enable set. The window, the four multiwindows
 * and the block weights are per core in unite mode; the rest is the same
 * on both cores. Vendor writes the weight SRAM in the config path only when
 * one ISP is driven by one device (is_single), which this driver always is.
 */
static void rkisp2_params_rawawb(struct rkisp2_params *params,
				 union rkisp2_params_block block)
{
	const struct rkisp2_params_rawawb *arg = block.rawawb;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int i, core;
	u32 val, h_offs, h_size;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_RAWAWB_CTRL,
					ISP3X_MODULE_EN |
					RKISP2_MEAS_CTRL_DONE);
		params->meas_3a &= ~ISP2X_3A_RAWAWB;
		params->meas_stats &= ~RKISP2_MEAS_RAWAWB;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	rkisp2_write(rkisp2, ISP3X_RAWAWB_BLK_CTRL,
		     (arg->blk_measure_enable & 0x1) |
		     (arg->blk_measure_mode & 0x1) << 1 |
		     (arg->blk_measure_xytype & 0x1) << 2 |
		     (arg->blk_rtdw_measure_en & 0x1) << 3 |
		     (arg->blk_measure_illu_idx & 0x7) << 4 |
		     (arg->blk_with_luma_wei_en & 0x1) << 8);

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		rkisp2_params_meas_window(rkisp2, core, &arg->meas_window,
					  &h_offs, &h_size);
		rkisp2_write_core(rkisp2, core, ISP3X_RAWAWB_WIN_OFFS,
				  RKISP2_CIF_ISP_PACK_2SHORT(h_offs,
							     arg->meas_window.v_offs));
		rkisp2_write_core(rkisp2, core, ISP3X_RAWAWB_WIN_SIZE,
				  RKISP2_CIF_ISP_PACK_2SHORT(h_size,
							     arg->meas_window.v_size));
	}

	rkisp2_write(rkisp2, ISP3X_RAWAWB_LIMIT_RG_MAX,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->limits[1].r,
						arg->limits[1].g));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_LIMIT_BY_MAX,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->limits[1].b,
						arg->limits[1].y));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_LIMIT_RG_MIN,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->limits[0].r,
						arg->limits[0].g));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_LIMIT_BY_MIN,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->limits[0].b,
						arg->limits[0].y));

	rkisp2_write(rkisp2, ISP3X_RAWAWB_WEIGHT_CURVE_CTRL,
		     (arg->wp_luma_wei_en[0] & 0x1) |
		     (arg->wp_luma_wei_en[1] & 0x1) << 1 |
		     (arg->wp_blk_wei_en[0] & 0x1) << 2 |
		     (arg->wp_blk_wei_en[1] & 0x1) << 3 |
		     (arg->wp_hist_xytype & 0x1) << 4);

	rkisp2_write(rkisp2, ISP3X_RAWAWB_YWEIGHT_CURVE_XCOOR03,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->weicurve_y[0],
					       arg->weicurve_y[1],
					       arg->weicurve_y[2],
					       arg->weicurve_y[3]));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_YWEIGHT_CURVE_XCOOR47,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->weicurve_y[4],
					       arg->weicurve_y[5],
					       arg->weicurve_y[6],
					       arg->weicurve_y[7]));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_YWEIGHT_CURVE_XCOOR8,
		     arg->weicurve_y[8]);
	rkisp2_write(rkisp2, ISP3X_RAWAWB_YWEIGHT_CURVE_YCOOR03,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->weicurve_w[0],
					       arg->weicurve_w[1],
					       arg->weicurve_w[2],
					       arg->weicurve_w[3]));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_YWEIGHT_CURVE_YCOOR47,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->weicurve_w[4],
					       arg->weicurve_w[5],
					       arg->weicurve_w[6],
					       arg->weicurve_w[7]));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_YWEIGHT_CURVE_YCOOR8,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->weicurve_w[8],
						arg->pre_wbgain_inv[0]));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_PRE_WBGAIN_INV,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->pre_wbgain_inv[1],
						arg->pre_wbgain_inv[2]));

	/* UV regions: 4 vertices then 4 inverse slopes, 0x20 per region. */
	for (i = 0; i < RKISP2_RAWAWB_REGION_NUM; i++) {
		const struct rkisp2_rawawb_uv_region *uv = &arg->uv[i];
		u32 base = ISP3X_RAWAWB_UV_DETC_VERTEX0_0 + 0x20 * i;
		unsigned int j;

		for (j = 0; j < 4; j++)
			rkisp2_write(rkisp2, base + 4 * j,
				     RKISP2_CIF_ISP_PACK_2SHORT(uv->vertex_u[j],
								uv->vertex_v[j]));
		for (j = 0; j < 4; j++)
			rkisp2_write(rkisp2, base + 0x10 + 4 * j, uv->islope[j]);
	}

	/* RGB to rotated YUV: ROT{Y,U,V}_0 = mat0|mat1, _1 = mat2|offset. */
	for (i = 0; i < 3; i++) {
		rkisp2_write(rkisp2, ISP3X_RAWAWB_YUV_RGB2ROTY_0 + 8 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->rgb2ryuv_mat[i][0],
							arg->rgb2ryuv_mat[i][1]));
		rkisp2_write(rkisp2, ISP3X_RAWAWB_YUV_RGB2ROTY_1 + 8 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->rgb2ryuv_mat[i][2],
							arg->rgb2ryuv_ofs[i]));
	}

	/* 3D YUV light sources, 0x20 per light source. */
	for (i = 0; i < RKISP2_RAWAWB_YUV_LS_NUM; i++) {
		const struct rkisp2_rawawb_yuv_ls *ls = &arg->yuv_ls[i];
		u32 base = ISP3X_RAWAWB_YUV_X_COOR_Y_0 + 0x20 * i;
		unsigned int j;

		for (j = 0; j < 3; j++)
			rkisp2_write(rkisp2, base + 4 * j,
				     RKISP2_CIF_ISP_PACK_2SHORT(ls->coor_x1[j],
								ls->vec_x21[j]));
		rkisp2_write(rkisp2, base + 0xc,
			     RKISP2_CIF_ISP_PACK_4BYTE(ls->dis_x1x2, 0,
						       ls->rotu[0],
						       ls->rotu[1]));
		rkisp2_write(rkisp2, base + 0x10,
			     RKISP2_CIF_ISP_PACK_4BYTE(ls->rotu[2], ls->rotu[3],
						       ls->rotu[4],
						       ls->rotu[5]));
		for (j = 0; j < 3; j++)
			rkisp2_write(rkisp2, base + 0x14 + 4 * j,
				     RKISP2_CIF_ISP_PACK_2SHORT(ls->th[2 * j],
								ls->th[2 * j + 1]));
	}

	rkisp2_write(rkisp2, ISP3X_RAWAWB_RGB2XY_WT01,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->rgb2xy_wt[0],
						arg->rgb2xy_wt[1]));
	rkisp2_write(rkisp2, ISP3X_RAWAWB_RGB2XY_WT2, arg->rgb2xy_wt[2]);
	for (i = 0; i < 3; i++)
		rkisp2_write(rkisp2, ISP3X_RAWAWB_RGB2XY_MAT0_XY + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->rgb2xy_mat_x[i],
							arg->rgb2xy_mat_y[i]));

	/* XY regions: NOR_X, NOR_Y, BIG_X, BIG_Y, 0x18 per region. */
	for (i = 0; i < RKISP2_RAWAWB_REGION_NUM; i++) {
		const struct rkisp2_rawawb_xy_region *xy = &arg->xy[i];
		u32 base = ISP3X_RAWAWB_XY_DETC_NOR_X_0 + 0x18 * i;

		rkisp2_write(rkisp2, base,
			     RKISP2_CIF_ISP_PACK_2SHORT(xy->nor_x[0],
							xy->nor_x[1]));
		rkisp2_write(rkisp2, base + 4,
			     RKISP2_CIF_ISP_PACK_2SHORT(xy->nor_y[0],
							xy->nor_y[1]));
		rkisp2_write(rkisp2, base + 8,
			     RKISP2_CIF_ISP_PACK_2SHORT(xy->big_x[0],
							xy->big_x[1]));
		rkisp2_write(rkisp2, base + 0xc,
			     RKISP2_CIF_ISP_PACK_2SHORT(xy->big_y[0],
							xy->big_y[1]));
	}

	/*
	 * Four bits per exclusion region: excen0, excen1, measen, domain.
	 * Regions 4 to 6 have no measen bit.
	 */
	val = (arg->multiwindow_en & 0x1) << 31;
	for (i = 0; i < RKISP2_RAWAWB_REGION_NUM; i++) {
		const struct rkisp2_rawawb_exc_region *exc = &arg->exc[i];

		val |= ((exc->excen[0] & 0x1) |
			(exc->excen[1] & 0x1) << 1 |
			(i < 4 ? (exc->measen & 0x1) << 2 : 0) |
			(exc->domain & 0x1) << 3) << (4 * i);
	}
	rkisp2_write(rkisp2, ISP3X_RAWAWB_MULTIWINDOW_EXC_CTRL, val);

	/*
	 * MULTIWINDOWn_SIZE holds the window's end coordinate, not its size:
	 * rkaiq fills vendor's *_size fields with offset + size
	 * (Isp3xParams.cpp convertAiqAwbToIsp3xParams()) and its unite
	 * splitter adds each core's offset back after the split
	 * (IspParamsSplitter.cpp). Vendor writes the field unchanged.
	 */
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		for (i = 0; i < RKISP2_RAWAWB_MULTIWINDOW_NUM; i++) {
			const struct rkisp2_isp_window *win = &arg->multiwindow[i];

			rkisp2_params_meas_window(rkisp2, core, win,
						  &h_offs, &h_size);
			rkisp2_write_core(rkisp2, core,
					  ISP3X_RAWAWB_MULTIWINDOW0_OFFS + 8 * i,
					  RKISP2_CIF_ISP_PACK_2SHORT(h_offs,
								     win->v_offs));
			rkisp2_write_core(rkisp2, core,
					  ISP3X_RAWAWB_MULTIWINDOW0_SIZE + 8 * i,
					  RKISP2_CIF_ISP_PACK_2SHORT(h_offs + h_size,
								     win->v_offs +
								     win->v_size));
		}
	}

	for (i = 0; i < RKISP2_RAWAWB_REGION_NUM; i++) {
		const struct rkisp2_rawawb_exc_region *exc = &arg->exc[i];

		rkisp2_write(rkisp2, ISP3X_RAWAWB_EXC_WP_REGION0_XU + 8 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(exc->xu[0], exc->xu[1]));
		rkisp2_write(rkisp2, ISP3X_RAWAWB_EXC_WP_REGION0_YV + 8 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(exc->yv[0], exc->yv[1]));
	}

	/* Block weights: 45 words of five 6-bit weights to the WRAM port. */
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		for (i = 0; i < RKISP2_RAWAWB_WEIGHT_NUM / 5; i++) {
			u8 w[5];
			unsigned int j;

			for (j = 0; j < 5; j++)
				w[j] = rkisp2_hist_weight(rkisp2, core,
							  arg->weights,
							  5 * i + j, 15);
			rkisp2_write_core(rkisp2, core,
					  ISP3X_RAWAWB_WRAM_DATA_BASE,
					  (w[0] & 0x3f) | (w[1] & 0x3f) << 6 |
					  (w[2] & 0x3f) << 12 |
					  (w[3] & 0x3f) << 18 |
					  (w[4] & 0x3f) << 24);
		}
	}

	val = ISP3X_MODULE_EN |
	      (arg->uv_en[0] & 0x1) << 1 |
	      (arg->xy_en[0] & 0x1) << 2 |
	      (arg->yuv3d_en[0] & 0x1) << 3 |
	      (arg->yuv3d_ls_idx[0] & 0x7) << 4 |
	      (arg->yuv3d_ls_idx[1] & 0x7) << 7 |
	      (arg->yuv3d_ls_idx[2] & 0x7) << 10 |
	      (arg->yuv3d_ls_idx[3] & 0x7) << 13 |
	      (arg->wind_size & 0x1) << 18 |
	      (arg->lsc_bypass_en & 0x1) << 19 |
	      (arg->light_num & 0x7) << 20 |
	      (arg->uv_en[1] & 0x1) << 24 |
	      (arg->xy_en[1] & 0x1) << 25 |
	      (arg->yuv3d_en[1] & 0x1) << 26;
	rkisp2_write(rkisp2, ISP3X_RAWAWB_CTRL, val);

	val = rkisp2_read(rkisp2, ISP3X_VI_ISP_PATH);
	val &= ~ISP3X_RAWAWB_SEL(3);
	val |= ISP3X_RAWAWB_SEL(arg->rawawb_sel);
	rkisp2_write(rkisp2, ISP3X_VI_ISP_PATH, val);

	params->meas_3a |= ISP2X_3A_RAWAWB;
	params->meas_stats |= RKISP2_MEAS_RAWAWB;
}

/*
 * One big AE engine: its register block, 3A interrupt and stats flag.
 * Vendor numbers them rawae1 = RAWAE_BIG2 (3A CH1), rawae2 = RAWAE_BIG3
 * (CH2) and rawae3 = RAWAE_BIG1 (3A RAWAE_BIG, own tap select).
 */
struct rkisp2_ae_big_engine {
	u32 base;
	u32 irq;
	u32 meas;
	bool rawae3;
};

static const struct rkisp2_ae_big_engine *
rkisp2_params_ae_big_engine(unsigned int type)
{
	static const struct rkisp2_ae_big_engine rawae1 = {
		ISP3X_RAWAE_BIG2_BASE, ISP2X_3A_RAWAE_CH1, RKISP2_MEAS_RAWAE1,
		false,
	};

	static const struct rkisp2_ae_big_engine rawae2 = {
		ISP3X_RAWAE_BIG3_BASE, ISP2X_3A_RAWAE_CH2, RKISP2_MEAS_RAWAE2,
		false,
	};

	static const struct rkisp2_ae_big_engine rawae3 = {
		ISP3X_RAWAE_BIG1_BASE, ISP2X_3A_RAWAE_BIG, RKISP2_MEAS_RAWAE3,
		true,
	};

	switch (type) {
	case RKISP2_PARAMS_BLOCK_RAWAE1:
		return &rawae1;
	case RKISP2_PARAMS_BLOCK_RAWAE2:
		return &rawae2;
	case RKISP2_PARAMS_BLOCK_RAWAE3:
		return &rawae3;
	default:
		return NULL;
	}
}

/*
 * Big AE window: vendor isp_rawaebig_config() then isp_rawaebig_enable().
 * Config keeps the CTRL enable bit and enable sets it, so ENABLE writes
 * CTRL once with the enable set. The window, the cell size (which vendor
 * derives from the core's own width) and the subwindows are per core in
 * unite mode; vendor takes the core width as half the frame plus the
 * 128-column overlap there.
 */
static void rkisp2_params_ae_big(struct rkisp2_params *params,
				 union rkisp2_params_block block)
{
	static const u32 ae_wnd_num[] = { 1, 5, 15, 15 };
	const struct rkisp2_params_ae_big *arg = block.ae_big;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	const struct rkisp2_ae_big_engine *eng;
	u32 width, height, wnd, n, val, ctrl, h_offs, h_size, bh, bv;
	unsigned int i, core;

	eng = rkisp2_params_ae_big_engine(block.header->type);
	if (!eng)
		return;
	/* RAWAE_BIG1 belongs to the AF engine in AF-AE mode (vendor). */
	if (eng->rawae3 && params->afaemode)
		return;
	ctrl = eng->base + ISP3X_RAWAE_BIG_CTRL;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ctrl,
					ISP3X_RAWAE_BIG_EN |
					RKISP2_RAWAE_BIG_CTRL_STATUS);
		params->meas_3a &= ~eng->irq;
		params->meas_stats &= ~eng->meas;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	wnd = min_t(u32, arg->wnd_num, ARRAY_SIZE(ae_wnd_num) - 1);
	n = ae_wnd_num[wnd];

	val = ISP3X_RAWAE_BIG_EN | ISP3X_RAWAE_BIG_WND0_NUM(wnd);
	if (arg->subwin_en[0])
		val |= ISP3X_RAWAE_BIG_WND1_EN;
	if (arg->subwin_en[1])
		val |= ISP3X_RAWAE_BIG_WND2_EN;
	if (arg->subwin_en[2])
		val |= ISP3X_RAWAE_BIG_WND3_EN;
	if (arg->subwin_en[3])
		val |= ISP3X_RAWAE_BIG_WND4_EN;
	rkisp2_write(rkisp2, ctrl, val);

	width = rkisp2->resizer_devs[0].sink_size.width;
	height = rkisp2->resizer_devs[0].sink_size.height;
	if (rkisp2_is_unite(rkisp2))
		width = width / 2 + RKISP2_UNITE_EXTEND_PIXEL;

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		rkisp2_params_meas_window(rkisp2, core, &arg->meas_window,
					  &h_offs, &h_size);
		rkisp2_write_core(rkisp2, core,
				  eng->base + ISP3X_RAWAE_BIG_OFFSET,
				  RKISP2_CIF_ISP_PACK_2SHORT(h_offs,
							     arg->meas_window.v_offs));

		bh = h_size / n;
		if (bh * n + h_offs + 1 > width)
			bh -= 1;
		bv = arg->meas_window.v_size / n;
		if (bv * n + arg->meas_window.v_offs + 2 > height)
			bv -= 1;
		if (bv % 2)
			bv -= 1;
		rkisp2_write_core(rkisp2, core,
				  eng->base + ISP3X_RAWAE_BIG_BLK_SIZE,
				  RKISP2_CIF_ISP_PACK_2SHORT(bh, bv));

		for (i = 0; i < RKISP2_AE_BIG_SUBWIN_NUM; i++) {
			const struct rkisp2_isp_window *win = &arg->subwin[i];

			rkisp2_params_meas_window(rkisp2, core, win,
						  &h_offs, &h_size);
			rkisp2_write_core(rkisp2, core,
					  eng->base +
					  ISP3X_RAWAE_BIG_WND1_OFFSET + 8 * i,
					  RKISP2_CIF_ISP_PACK_2SHORT(h_offs,
								     win->v_offs));
			rkisp2_write_core(rkisp2, core,
					  eng->base +
					  ISP3X_RAWAE_BIG_WND1_SIZE + 8 * i,
					  RKISP2_CIF_ISP_PACK_2SHORT(h_offs + h_size,
								     win->v_offs +
								     win->v_size));
		}
	}

	val = rkisp2_read(rkisp2, ISP3X_VI_ISP_PATH);
	if (eng->rawae3) {
		val &= ~ISP3X_RAWAE3_SEL(3);
		val |= ISP3X_RAWAE3_SEL(arg->rawae_sel);
	} else {
		val &= ~ISP3X_RAWAE012_SEL(3);
		val |= ISP3X_RAWAE012_SEL(arg->rawae_sel);
	}
	rkisp2_write(rkisp2, ISP3X_VI_ISP_PATH, val);

	params->meas_3a |= eng->irq;
	params->meas_stats |= eng->meas;
}

/*
 * AF-AE mode: vendor isp_rawaebig_config_foraf() points RAWAE_BIG1 at AF
 * window A (as the core got it) with a 15x15 grid, keeping its enable.
 */
static void rkisp2_params_af_ae(struct rkisp2_params *params,
				const struct rkisp2_params_af *arg)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	u32 base = ISP3X_RAWAE_BIG1_BASE;
	u32 val, h_offs, h_size;
	unsigned int core;

	val = rkisp2_read(rkisp2, base + ISP3X_RAWAE_BIG_CTRL);
	val &= ISP3X_RAWAE_BIG_EN;
	val |= ISP3X_RAWAE_BIG_WND0_NUM(2);
	rkisp2_write(rkisp2, base + ISP3X_RAWAE_BIG_CTRL, val);

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		rkisp2_params_meas_window(rkisp2, core, &arg->win[0],
					  &h_offs, &h_size);
		rkisp2_write_core(rkisp2, core, base + ISP3X_RAWAE_BIG_OFFSET,
				  RKISP2_CIF_ISP_PACK_2SHORT(h_offs,
							     arg->win[0].v_offs));
		rkisp2_write_core(rkisp2, core, base + ISP3X_RAWAE_BIG_BLK_SIZE,
				  RKISP2_CIF_ISP_PACK_2SHORT(h_size / 15,
							     arg->win[0].v_size / 15));
	}
}

/*
 * AF focus measure: vendor isp_rawaf_config() then isp_rawaf_enable(),
 * written in the same order, including vendor's AF-off write before the
 * reprogramming and the CTRL write of the config step. Windows are per
 * core in unite mode. With ae_mode, RAWAE_BIG1 follows AF (vendor
 * isp_rawaebig_config_foraf() and isp_rawaebig_enable_foraf()), and its
 * results go out as the RAWAE3 stats block.
 *
 * Vendor clears afaemode_en after disabling the first core's RAWAE_BIG1, so
 * in unite mode its right core's RAWAE_BIG1 stays on. Here both cores' are
 * disabled (rkisp2_param_clear_bits() writes both).
 */
static void rkisp2_params_af(struct rkisp2_params *params,
			     union rkisp2_params_block block)
{
	const struct rkisp2_params_af *arg = block.af;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	u32 big1 = ISP3X_RAWAE_BIG1_BASE + ISP3X_RAWAE_BIG_CTRL;
	u32 ctrl, val, h_offs, h_size, v_offs, v_size;
	unsigned int i, core, num_win;
	u8 viir_en, v1_fir_sel;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_param_clear_bits(params, ISP3X_RAWAF_CTRL,
					ISP3X_RAWAF_EN | RKISP2_MEAS_CTRL_DONE);
		if (params->afaemode) {
			rkisp2_param_clear_bits(params, big1,
						ISP3X_RAWAE_BIG_EN |
						RKISP2_RAWAE_BIG_CTRL_STATUS);
			params->meas_3a &= ~ISP2X_3A_RAWAE_BIG;
			params->meas_stats &= ~RKISP2_MEAS_RAWAE3;
			params->afaemode = false;
		}
		params->meas_stats &= ~RKISP2_MEAS_RAWAF;
		return;
	}

	/*
	 * The grid request is for the frame this buffer applies to (the
	 * sequence rkisp2_params_configure() gives it). Alone, without
	 * BLOCK_ENABLE, it leaves the engine as it is.
	 */
	if (block.header->flags & RKISP2_PARAMS_FL_AF_GRID) {
		params->af_grid = true;
		params->af_grid_seq = rkisp2->isp.frame_sequence + 1;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	/* To config, AF must be off. */
	ctrl = rkisp2_read(rkisp2, ISP3X_RAWAF_CTRL);
	if (ctrl & ISP3X_RAWAF_EN)
		rkisp2_write(rkisp2, ISP3X_RAWAF_CTRL,
			     ctrl & ~(RKISP2_MEAS_CTRL_DONE | ISP3X_RAWAF_EN));

	num_win = min_t(u32, arg->num_afm_win, RKISP2_AF_WIN_NUM);
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		for (i = 0; i < num_win; i++) {
			rkisp2_params_meas_window(rkisp2, core, &arg->win[i],
						  &h_offs, &h_size);
			/* Vendor's u16 arithmetic. */
			h_size &= 0xffff;
			h_offs &= 0xffff;
			v_size = arg->win[i].v_size;
			v_offs = arg->win[i].v_offs;
			h_offs = max_t(u32, h_offs, 2);
			v_offs = max_t(u32, v_offs, 1);
			if (i == 0) {
				h_size = h_size / 15 * 15;
				v_size = v_size / 15 * 15;
			}
			rkisp2_write_core(rkisp2, core,
					  ISP3X_RAWAF_OFFSET_WINA + 8 * i,
					  RKISP2_CIF_ISP_PACK_2SHORT(v_offs, h_offs));
			rkisp2_write_core(rkisp2, core,
					  ISP3X_RAWAF_SIZE_WINA + 8 * i,
					  RKISP2_CIF_ISP_PACK_2SHORT(v_size, h_size));
		}
	}

	val = rkisp2_read(rkisp2, ISP3X_RAWAF_THRES);
	val &= ~0xffff;
	val |= arg->afm_thres;
	rkisp2_write(rkisp2, ISP3X_RAWAF_THRES, val);

	rkisp2_write(rkisp2, ISP3X_RAWAF_VAR_SHIFT,
		     (arg->lum_var_shift[1] & 0x7) << 20 |
		     (arg->lum_var_shift[0] & 0x7) << 16 |
		     (arg->afm_var_shift[1] & 0x7) << 4 |
		     (arg->afm_var_shift[0] & 0x7));

	for (i = 0; i < RKISP2_AF_GAMMA_NUM / 2; i++)
		rkisp2_write(rkisp2, ISP3X_RAWAF_GAMMA_Y0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->gamma_y[2 * i],
							arg->gamma_y[2 * i + 1]));
	rkisp2_write(rkisp2, ISP3X_RAWAF_GAMMA_Y8,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->gamma_y[16], 0));

	rkisp2_write(rkisp2, ISP3X_RAWAF_HVIIR_VAR_SHIFT,
		     (arg->v2iir_var_shift & 0x7) << 12 |
		     (arg->v1iir_var_shift & 0x7) << 8 |
		     (arg->h2iir_var_shift & 0x7) << 4 |
		     (arg->h1iir_var_shift & 0x7));

	rkisp2_write(rkisp2, ISP3X_RAWAF_HIIR_THRESH,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->h_fv_thresh,
						arg->v_fv_thresh));

	for (i = 0; i < RKISP2_AF_VFIR_COE_NUM; i++)
		rkisp2_write(rkisp2, ISP3X_RAWAF_V_FIR_COE0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->v1fir_coe[i],
							arg->v2fir_coe[i]));

	rkisp2_write(rkisp2, ISP3X_RAWAF_HIGHLIT_THRESH, arg->highlit_thresh);

	viir_en = arg->gaus_en ? arg->viir_en : 0;
	v1_fir_sel = viir_en ? arg->v1_fir_sel : 0;

	ctrl &= ISP3X_RAWAF_EN;
	if (arg->hiir_en) {
		ctrl |= ISP3X_RAWAF_HIIR_EN;
		for (i = 0; i < RKISP2_AF_HIIR_COE_NUM / 2; i++) {
			rkisp2_write(rkisp2, ISP3X_RAWAF_H1_IIR1_COE01 + 4 * i,
				     RKISP2_CIF_ISP_PACK_2SHORT(arg->h1iir1_coe[2 * i],
								arg->h1iir1_coe[2 * i + 1]));
			rkisp2_write(rkisp2, ISP3X_RAWAF_H1_IIR2_COE01 + 4 * i,
				     RKISP2_CIF_ISP_PACK_2SHORT(arg->h1iir2_coe[2 * i],
								arg->h1iir2_coe[2 * i + 1]));
			rkisp2_write(rkisp2, ISP3X_RAWAF_H2_IIR1_COE01 + 4 * i,
				     RKISP2_CIF_ISP_PACK_2SHORT(arg->h2iir1_coe[2 * i],
								arg->h2iir1_coe[2 * i + 1]));
			rkisp2_write(rkisp2, ISP3X_RAWAF_H2_IIR2_COE01 + 4 * i,
				     RKISP2_CIF_ISP_PACK_2SHORT(arg->h2iir2_coe[2 * i],
								arg->h2iir2_coe[2 * i + 1]));
		}
	}
	if (viir_en) {
		ctrl |= ISP3X_RAWAF_VIIR_EN;
		for (i = 0; i < RKISP2_AF_V1IIR_COE_NUM; i++)
			rkisp2_write(rkisp2, ISP3X_RAWAF_V_IIR_COE0 + 4 * i,
				     RKISP2_CIF_ISP_PACK_2SHORT(arg->v1iir_coe[i],
								i < RKISP2_AF_V2IIR_COE_NUM ?
								arg->v2iir_coe[i] : 0));
	}
	if (arg->ldg_en) {
		ctrl |= ISP3X_RAWAF_LDG_EN;
		for (i = 0; i < RKISP2_AF_CURVE_NUM; i++) {
			rkisp2_write(rkisp2, ISP3X_RAWAF_H_CURVEL + 16 * i,
				     arg->curve_h[i].lumth |
				     arg->curve_h[i].gain << 8 |
				     (u32)arg->curve_h[i].gslp << 16);
			rkisp2_write(rkisp2, ISP3X_RAWAF_V_CURVEL + 16 * i,
				     arg->curve_v[i].lumth |
				     arg->curve_v[i].gain << 8 |
				     (u32)arg->curve_v[i].gslp << 16);
		}
	}

	ctrl |= (arg->y_mode & 0x1) << 13 |
		(arg->ae_mode & 0x1) << 12 |
		(arg->v2_fv_mode & 0x1) << 11 |
		(arg->v1_fv_mode & 0x1) << 10 |
		(arg->h2_fv_mode & 0x1) << 9 |
		(arg->h1_fv_mode & 0x1) << 8 |
		(arg->accu_8bit_mode & 0x1) << 6 |
		(v1_fir_sel & 0x1) << 3 |
		(arg->gaus_en & 0x1) << 2 |
		(arg->gamma_en & 0x1) << 1;
	rkisp2_write(rkisp2, ISP3X_RAWAF_CTRL, ctrl);

	val = rkisp2_read(rkisp2, ISP3X_VI_ISP_PATH);
	val &= ~ISP3X_RAWAF_SEL(3);
	val |= ISP3X_RAWAF_SEL(arg->rawaf_sel);
	rkisp2_write(rkisp2, ISP3X_VI_ISP_PATH, val);

	params->afaemode = !!arg->ae_mode;
	if (params->afaemode)
		rkisp2_params_af_ae(params, arg);

	/* Enable step (vendor isp_rawaf_enable()). */
	val = rkisp2_read(rkisp2, ISP3X_RAWAF_CTRL);
	val &= ~RKISP2_MEAS_CTRL_DONE;
	rkisp2_write(rkisp2, ISP3X_RAWAF_CTRL, val | ISP3X_RAWAF_EN);
	if (params->afaemode) {
		val = rkisp2_read(rkisp2, big1);
		val &= ~RKISP2_RAWAE_BIG_CTRL_STATUS;
		rkisp2_write(rkisp2, big1, val | ISP3X_RAWAE_BIG_EN);
		params->meas_3a |= ISP2X_3A_RAWAE_BIG;
		params->meas_stats |= RKISP2_MEAS_RAWAE3;
	}
	params->meas_stats |= RKISP2_MEAS_RAWAF;
}

/*
 * CAC and LDCH meshes (phase 4). The geometry follows the uAPI comments of
 * struct rkisp2_params_cac and struct rkisp2_params_ldch.
 */
static u32 rkisp2_cac_cells(u32 pixels)
{
	return (pixels + 126) >> 7;
}

static u32 rkisp2_ldch_hsize(u32 width)
{
	return ((width + 15) / 16 + 2) / 2;
}

static u32 rkisp2_ldch_vsize(u32 height)
{
	return (height + 7) / 8 + 1;
}

/*
 * The mesh length in words an enabled block of this type must carry for a
 * sink of width x height, or 0 if it cannot be enabled at all (LDCH in
 * dual-ISP mode, or more than the uAPI cap).
 */
static u32 rkisp2_params_mesh_len(u16 type, u32 width, u32 height, bool unite)
{
	u32 len;

	switch (type) {
	case RKISP2_PARAMS_BLOCK_CAC:
		len = rkisp2_cac_cells(width) * rkisp2_cac_cells(height) * 9 * 2;
		return len <= RKISP2_CAC_MESH_MAX ? len : 0;
	case RKISP2_PARAMS_BLOCK_LDCH:
		if (unite)
			return 0;
		len = rkisp2_ldch_hsize(width) * rkisp2_ldch_vsize(height);
		return len <= RKISP2_LDCH_MESH_MAX ? len : 0;
	default:
		return 0;
	}
}

/* Both buffers of every core were allocated. */
static bool rkisp2_params_mesh_ready(const struct rkisp2_params *params,
				     const struct rkisp2_params_mesh *mesh)
{
	unsigned int core;

	for (core = 0; core < rkisp2_num_cores(params->rkisp2); core++)
		if (!mesh->buf[core][0].vaddr || !mesh->buf[core][1].vaddr)
			return false;
	return true;
}

/*
 * LDCH stops the ISP on this driver: the first LDCH frame completes, then
 * LDCH_STS reports MAP_ERR (bit 29) and no further frame ends arrive until
 * the stream stops (board phase4a2, phase4b and phase4c, with and without
 * the pre-read guard, with one mesh and with two). The mesh, its sizes and
 * the registers match vendor and rkaiq; the remaining difference is that
 * this driver forces a shadow update for every params buffer (in readback
 * only between frames, rkisp2_params_isr()), which vendor's single-sensor
 * path never does while streaming. Until that is resolved an enabled LDCH
 * block is rejected at QBUF, so userspace cannot stall the camera.
 * ldch_experimental=1 lets it through for board tests. It is writable at
 * runtime (root only) and read at each QBUF and at stream start, so a test
 * can turn it on and back off without a reboot; set it while no camera
 * runs. See docs/isp30-params-handoff.md.
 */
static bool ldch_experimental;
module_param(ldch_experimental, bool, 0644);
/*
 * Bayer 3DNR keeps an IIR, a current and a downscaled frame per core
 * (rkisp2_bay3d_sizes()): 5.7 MiB at 1536x864, 12.9 MiB at 2304x1296,
 * 51.6 MiB at 4608x2592. An enable that needs more than this is rejected.
 * The default admits the largest size proven on the board, 2304x1296: it
 * ran 600/600 frames at 60 and at 90 fps; at 120 fps the ISP fell behind
 * the sensor and stopped after four frames, the readback overload that
 * now drops frames instead (README.md). Full resolution is untested.
 */
static unsigned int bay3d_max_mib = 16;
module_param(bay3d_max_mib, uint, 0444);
MODULE_PARM_DESC(bay3d_max_mib,
		 "Largest Bayer 3DNR allocation in MiB (default 16: up to 2304x1296; 4608x2592 needs 52)");
MODULE_PARM_DESC(ldch_experimental,
		 "Accept LDCH blocks (default off: LDCH stalls the ISP with MAP_ERR; read at QBUF and stream start)");

/* The cap, for the read-only RKISP2_CID_BAY3D_MAX_MIB control. */
unsigned int rkisp2_params_bay3d_max_mib(void)
{
	return bay3d_max_mib;
}

/*
 * Board experiments on the LDCH stall: how an LDCH block is programmed and
 * latched (rkisp2_ldch_mode_flags(), README.md). Writable at runtime, read
 * once per stream at stream start; only with ldch_experimental=1 and a
 * single ISP (dual-ISP mode always uses mode 0, and LDCH is refused there).
 */
static unsigned int ldch_mode;

static int rkisp2_ldch_mode_set(const char *val, const struct kernel_param *kp)
{
	return param_set_uint_minmax(val, kp, 0, RKISP2_LDCH_MODE_MAX);
}

static const struct kernel_param_ops rkisp2_ldch_mode_ops = {
	.set = rkisp2_ldch_mode_set,
	.get = param_get_uint,
};

module_param_cb(ldch_mode, &rkisp2_ldch_mode_ops, &ldch_mode, 0644);
MODULE_PARM_DESC(ldch_mode,
		 "LDCH experiment mode, read at stream start, needs ldch_experimental=1 (default 0, see README)");

/*
 * A readback stream applies each params buffer at the idle point between
 * two raw frames (rkisp2_dmarx_isp_frame_end()), with no frame in flight,
 * then forces the shadow update (ISP_CFG_UPD) and only then starts the next
 * read. The overload wedge came from forcing the update into a frame that
 * had already started; at the idle point nothing is running.
 *
 * N leaves the shadow update to CFG_UPD_PERMANENT instead, as vendor's
 * single-sensor readback does (it forces only for a readback mode change,
 * several sensors or a double frame, rkisp.c:773-777, 921-941). On the
 * board that left the 3A engines without results: AE lite mean 0 and big AE
 * done=0 on every frame, a near-empty AWB RAM (readback-board.md), while
 * the forced update had them all working. Kept for experiments only.
 */
static bool rawrd_force_upd = true;
module_param(rawrd_force_upd, bool, 0644);
MODULE_PARM_DESC(rawrd_force_upd,
		 "Force the shadow update for readback params applied between frames (default Y; N empties the 3A stats)");

/*
 * Mesh pre-read priming (CAC and LDCH, rkisp2_params_lut_prime()).
 *
 * Both modules take their mesh from the MI LUT read DMA, which pre-reads it
 * "when en and isp force upd or frame end" (vendor rkisp.c:929-931). The
 * pre-read is armed by an update that finds the module enable already in
 * the shadow register: vendor enables them in the first params, before the
 * ISP starts (isp_params_v3x.c rkisp_params_first_cfg_v3x(); rkisp.c
 * 2378-2384), so the first frame end pre-reads, and vendor's multi-sensor
 * guard sets bit 0 while bit 0 is already latched (rkisp.c:929-941). This
 * driver enables CAC/LDCH in a running stream: the one forced update of
 * that application latches EN and the base together, so nothing pre-reads
 * before the first CAC/LDCH frame. The board fits that (not proven):
 * CAC_CTRL bit 31, which only the hardware sets (taken here as "mesh
 * loaded"), is clear when the enabling block is written and set by the
 * time the first CAC frame has hung (cac_ev slots 0 and 15, cacldch-e65b
 * cac-base); only the first CAC frame of a stream hangs; LDCH hits MAP_ERR
 * right after its first frame in every ldch_mode and with every mesh.
 *
 * Y (default): an application that enables CAC or LDCH or programs a new
 * mesh gets a second forced update, at the readback idle point, after the
 * one that latched EN and the base, and waits up to RKISP2_LUT_PRIME_US for
 * ISP_RIS FETCH_LUT_END before the next read can start. N: e659236
 * behaviour. Read at every such application; nothing happens with CAC and
 * LDCH off, and not for the stream-start (pre-queued) parameters.
 */
static bool lut_prime = true;
module_param(lut_prime, bool, 0644);
MODULE_PARM_DESC(lut_prime,
		 "Prime the CAC/LDCH mesh pre-read with a second forced update on enable or new mesh (default Y)");

#define RKISP2_LUT_PRIME_US		200
#define RKISP2_LUT_PRIME_STEP_US	2

/* The RKISP2_LDCH_F_* flags of one ldch_mode. */
static u32 rkisp2_ldch_mode_flags(u32 mode)
{
	switch (mode) {
	case 1:		/* vendor single sensor: never force while LDCH is involved */
		return RKISP2_LDCH_F_LATCH_CHANGE | RKISP2_LDCH_F_LATCH_ON;
	case 2:		/* vendor stream start: force the enabling update only */
		return RKISP2_LDCH_F_LATCH_ON;
	case 3:		/* mode 1 with the mesh latched a frame before the enable */
		return RKISP2_LDCH_F_LATCH_CHANGE | RKISP2_LDCH_F_LATCH_ON |
		       RKISP2_LDCH_F_TWO_STEP;
	case 4:		/* mode 2 with the mesh latched a frame before the enable */
		return RKISP2_LDCH_F_LATCH_ON | RKISP2_LDCH_F_TWO_STEP;
	case 5:		/* mode 2 without big mode at vendor's small sizes */
		return RKISP2_LDCH_F_LATCH_ON | RKISP2_LDCH_F_SMALL;
	case 6:		/* mode 1, LDCH reloads by its own force update bit */
		return RKISP2_LDCH_F_LATCH_CHANGE | RKISP2_LDCH_F_LATCH_ON |
		       RKISP2_LDCH_F_FORCE_UPD;
	case 7:		/* vendor multi-sensor readback guard, byte for byte */
		return RKISP2_LDCH_F_GUARD | RKISP2_LDCH_F_RMW;
	case 8:		/* mode 1, MAP_ERR written back at every frame end */
		return RKISP2_LDCH_F_LATCH_CHANGE | RKISP2_LDCH_F_LATCH_ON |
		       RKISP2_LDCH_F_CLR_ERR;
	case 9:		/* mode 0 without big mode at vendor's small sizes */
		return RKISP2_LDCH_F_GUARD | RKISP2_LDCH_F_SMALL;
	case 0:		/* the 8ae1c5e behaviour: forced update, pre-read guard */
	default:
		return RKISP2_LDCH_F_GUARD;
	}
}

/*
 * QBUF check of one block: an enabled CAC or LDCH block must carry exactly
 * the mesh the ISP sink size gives, and the driver must have its buffers.
 * Called from buf_prepare, before anything reaches the hardware.
 */
static int rkisp2_params_mesh_check(const struct rkisp2_params *params,
				    const struct v4l2_isp_params_block_header *hdr,
				    u32 width, u32 height)
{
	const struct rkisp2_params_mesh *mesh;
	u32 len, want;

	switch (hdr->type) {
	case RKISP2_PARAMS_BLOCK_CAC:
		mesh = &params->cac;
		len = ((const struct rkisp2_params_cac *)hdr)->mesh_len;
		break;
	case RKISP2_PARAMS_BLOCK_LDCH:
		mesh = &params->ldch;
		len = ((const struct rkisp2_params_ldch *)hdr)->mesh_len;
		break;
	default:
		return 0;
	}

	if (!(hdr->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return 0;

	if (hdr->type == RKISP2_PARAMS_BLOCK_LDCH &&
	    !READ_ONCE(ldch_experimental)) {
		dev_warn_ratelimited(params->rkisp2->dev,
				     "LDCH unsupported: stalls the ISP (MAP_ERR), see docs; block rejected\n");
		return -EINVAL;
	}

	want = rkisp2_params_mesh_len(hdr->type, width, height,
				      rkisp2_is_unite(params->rkisp2));
	if (!want || len != want) {
		dev_dbg(params->rkisp2->dev,
			"block %u: mesh of %u words, %ux%u needs %u\n",
			hdr->type, len, width, height, want);
		return -EINVAL;
	}

	if (!rkisp2_params_mesh_ready(params, mesh))
		return -ENOMEM;

	return 0;
}

/*
 * The buffer of @mesh this programming writes. A new params application
 * takes the buffer the hardware is not pointed at; a second block of the
 * same type in the same application overwrites the one the first block
 * filled, which the hardware has not latched yet (the shadow update comes
 * at the end of rkisp2_params_configure()).
 */
static unsigned int rkisp2_params_mesh_next(struct rkisp2_params *params,
					    struct rkisp2_params_mesh *mesh)
{
	if (mesh->seq != params->apply_seq) {
		mesh->cur = !mesh->cur;
		mesh->seq = params->apply_seq;
	}
	return mesh->cur;
}

/*
 * Mesh reuse (CAC and LDCH). Both modules fetch their mesh through the MI
 * LUT read DMA, which pre-reads it when the module is on and the ISP gets
 * a forced update, and again at frame end (vendor rkisp.c:929-931). The
 * params of a readback frame are applied right at that frame end, so
 * rewriting MI_LUT_*_RD_BASE and the sizes there, and moving to the other
 * buffer for every params buffer, changes them under a pre-read in flight.
 * On the board that stalled LDCH (MAP_ERR, the frame after the first
 * base change never ends) and, now and then, CAC (rawrd_watchdog with
 * rawrd_frameloss). Vendor writes them only when rkaiq hands over a new
 * mesh buffer (isp_params_v3x.c:2994-3006, 3629-3640), which it does only
 * when the mesh changes. Here the same: a block whose mesh equals the one
 * the hardware is on keeps its buffer and leaves the LUT registers alone;
 * only a new mesh, or the enable, programs the other buffer.
 */

/*
 * CAC stall trace (struct rkisp2_cac_trace): record one event. Only called
 * while CAC is on in this stream; the readback watchdog takes the last slot.
 */
static void rkisp2_cac_trace(struct rkisp2_params *params, u32 what, u32 a,
			     u32 b, u32 c, u32 d)
{
	struct rkisp2_cac_trace *t = &params->cac_trace;
	unsigned int i;

	if ((what & 0xff) == RKISP2_CAC_EV_WATCHDOG)
		i = RKISP2_CAC_TRACE_LEN - 1;
	else if (t->n < RKISP2_CAC_TRACE_LEN - 1)
		i = t->n;
	else
		i = RKISP2_CAC_TRACE_LEN;
	t->n++;
	if (i == RKISP2_CAC_TRACE_LEN)
		return;
	t->ev[i].frame = params->rkisp2->isp.frame_sequence;
	t->ev[i].what = what;
	t->ev[i].a = a;
	t->ev[i].b = b;
	t->ev[i].c = c;
	t->ev[i].d = d;
}

/* This core's CAC mesh columns, and the first of them, of @cols in all. */
static void rkisp2_cac_core_cols(struct rkisp2_device *rkisp2, u32 cols,
				 u32 width, unsigned int core, u32 *ccols,
				 u32 *first)
{
	*ccols = cols;
	*first = 0;
	if (rkisp2_is_unite(rkisp2)) {
		*ccols = min(cols, rkisp2_cac_cells(rkisp2_core_width(rkisp2, core,
								       width)));
		*first = core ? cols - *ccols : 0;
	}
}

/*
 * CAC. Vendor isp_cac_config() keeps the CAC_CTRL enable bit, adds the bypass
 * and center bits, writes PSF_PARA (shift, cfg_num), the center and the 22
 * strengths, points MI_LUT_CAC_RD_* at the mesh buffer and adds the LUT
 * enable while on; isp_cac_enable() then clears the enable, LUT enable and
 * force update bits and sets the enable and LUT enable. One CTRL write with
 * that end state here. Per core in dual-ISP mode: the mesh columns, cfg_num,
 * the sizes, the center x and the base (rkisp2_write_core()). An unchanged
 * mesh leaves the LUT registers and CAC_CTRL as they are (mesh reuse above).
 */
static void rkisp2_params_cac(struct rkisp2_params *params,
			      union rkisp2_params_block block)
{
	const struct rkisp2_params_cac *arg = block.cac;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	const struct v4l2_rect *sink = &rkisp2->resizer_devs[RKISP2_MAINPATH].sink_size;
	struct rkisp2_params_mesh *mesh = &params->cac;
	u32 cols, rows, ccols, first, start, cx, ctrl;
	unsigned int core, i, n;
	bool same;
	u32 before;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		ctrl = rkisp2_read(rkisp2, ISP3X_CAC_CTRL);
		if (ctrl & ISP3X_CAC_EN)
			rkisp2_write(rkisp2, ISP3X_CAC_CTRL,
				     ctrl & ~(ISP3X_CAC_EN | ISP3X_CAC_LUT_EN |
					      RKISP2_CAC_CTRL_FORCE_UPD));
		mesh->live = false;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	if (arg->mesh_len != rkisp2_params_mesh_len(RKISP2_PARAMS_BLOCK_CAC,
						    sink->width, sink->height,
						    rkisp2_is_unite(rkisp2)) ||
	    !rkisp2_params_mesh_ready(params, mesh)) {
		dev_warn_ratelimited(rkisp2->dev,
				     "CAC mesh does not fit %ux%u, block ignored\n",
				     sink->width, sink->height);
		return;
	}

	cols = rkisp2_cac_cells(sink->width);
	rows = rkisp2_cac_cells(sink->height);

	/* rkaiq's CAC grid is the big-mode one; HIST_BIG forces it too */
	rkisp2_param_set_bits(params, ISP3X_ISP_CTRL1,
			      ISP3X_BIGMODE_MANUAL | ISP3X_BIGMODE_FORCE_EN);

	/*
	 * Bit 31 (self force update) is set with every enable, as vendor
	 * v32/v39 do (isp_params_v32.c:3846); with v3x's cleared bit the first
	 * CAC frame stalls the readback (board: cacexp-board.md).
	 */
	ctrl = ISP3X_CAC_EN | ISP3X_CAC_LUT_EN | RKISP2_CAC_CTRL_FORCE_UPD |
	       (arg->bypass_en & 1) << 1 | (arg->center_en & 1) << 3;

	/*
	 * An unchanged mesh keeps its buffer, and MI_LUT_CAC_RD_* and CAC_CTRL
	 * are not written again (mesh reuse, above).
	 */
	before = rkisp2_read(rkisp2, ISP3X_CAC_CTRL);
	same = mesh->live;
	for (core = 0; same && core < rkisp2_num_cores(rkisp2); core++) {
		const u32 *cur = mesh->buf[core][mesh->cur].vaddr;

		rkisp2_cac_core_cols(rkisp2, cols, sink->width, core, &ccols,
				     &first);
		for (i = 0; same && i < rows * 2; i++)
			same = !memcmp(cur + i * ccols * 9,
				       &arg->mesh[(i * cols + first) * 9],
				       ccols * 9 * sizeof(u32));
	}

	n = same ? mesh->cur : rkisp2_params_mesh_next(params, mesh);
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		const struct rkisp2_dummy_buffer *buf = &mesh->buf[core][n];
		u32 *dst = buf->vaddr;

		rkisp2_cac_core_cols(rkisp2, cols, sink->width, core, &ccols,
				     &first);
		cx = arg->center_x;
		if (rkisp2_is_unite(rkisp2) && core) {
			start = (rkisp2_unite_split(sink->width) -
				 RKISP2_UNITE_EXTEND_PIXEL) / 4;
			cx = cx > start ? cx - start : 0;
		}

		rkisp2_write_core(rkisp2, core, ISP3X_CAC_PSF_PARA,
				  (arg->psf_sft_bit & 0xff) |
				  ((ccols * rows) & 0x7ff) << 8);
		rkisp2_write_core(rkisp2, core, ISP3X_CAC_STRENGTH_CENTER,
				  RKISP2_CIF_ISP_PACK_2SHORT(cx, arg->center_y));
		for (i = 0; i < RKISP2_CAC_STRENGTH_NUM / 2; i++)
			rkisp2_write_core(rkisp2, core, ISP3X_CAC_STRENGTH0 + 4 * i,
					  RKISP2_CIF_ISP_PACK_2SHORT(arg->strength[2 * i],
								     arg->strength[2 * i + 1]));

		if (!same) {
			/* Two planes (R, B) of rows lines; this core's columns of each. */
			for (i = 0; i < rows * 2; i++)
				memcpy(dst + i * ccols * 9,
				       &arg->mesh[(i * cols + first) * 9],
				       ccols * 9 * sizeof(u32));
			rkisp2_write_core(rkisp2, core, ISP3X_MI_LUT_CAC_RD_BASE,
					  buf->dma_addr);
			rkisp2_write_core(rkisp2, core, ISP3X_MI_LUT_CAC_RD_H_WSIZE,
					  ccols * 9);
			rkisp2_write_core(rkisp2, core, ISP3X_MI_LUT_CAC_RD_V_SIZE,
					  rows * 2);
		}
		if (!same || ctrl != mesh->ctrl)
			rkisp2_write_core(rkisp2, core, ISP3X_CAC_CTRL,
					  ctrl);
	}
	mesh->ctrl = ctrl;
	mesh->live = true;
	/* enable or new mesh: prime the pre-read (rkisp2_params_lut_prime()) */
	if (!same)
		params->lut_prime = true;
	rkisp2_cac_trace(params, RKISP2_CAC_EV_BLOCK |
			 (same ? RKISP2_CAC_EV_SAME : 0), before,
			 rkisp2_read(rkisp2, ISP3X_CAC_CTRL),
			 rkisp2_read(rkisp2, ISP3X_ISP_CTRL1),
			 rkisp2_read(rkisp2, ISP3X_MI_LUT_CAC_RD_BASE));
}

/* LDCH_STS bit 31 to write with an enable or a new mesh (ldch_mode) */
static u32 rkisp2_params_ldch_force(const struct rkisp2_params *params)
{
	return params->ldch_exp.flags & RKISP2_LDCH_F_FORCE_UPD ?
	       ISP3X_LDCH_FORCE_UPD : 0;
}

/*
 * LDCH. Vendor isp_ldch_config() points MI_LUT_LDCH_RD_* at the mesh and
 * isp_ldch_enable() sets or clears LDCH_STS bit 0 (a read-modify-write).
 * The enable is recorded in params->ldch_on: rkisp2_params_cfg_upd() sets
 * bit 0 for each forced shadow update and clears it again afterwards.
 * LDCH_STS bit 29 (map error) and bit 31 (force update) are hardware bits
 * and are never written back. Single ISP only (rejected at QBUF in dual-ISP
 * mode, see struct rkisp2_params_ldch).
 */
static void rkisp2_params_ldch(struct rkisp2_params *params,
			       union rkisp2_params_block block)
{
	const struct rkisp2_params_ldch *arg = block.ldch;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	const struct v4l2_rect *sink = &rkisp2->resizer_devs[RKISP2_MAINPATH].sink_size;
	struct rkisp2_params_mesh *mesh = &params->ldch;
	const struct rkisp2_dummy_buffer *buf;
	bool prime = false;
	u32 sts;

	sts = rkisp2_read(rkisp2, ISP3X_LDCH_STS) & ~RKISP2_LDCH_STS_STATUS;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		rkisp2_write(rkisp2, ISP3X_LDCH_STS, sts & ~ISP3X_LDCH_EN);
		if (params->ldch_on || params->ldch_exp.arm)
			params->ldch_exp.seq = params->apply_seq;
		params->ldch_on = false;
		params->ldch_exp.arm = false;
		mesh->live = false;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	if (rkisp2_read(rkisp2, ISP3X_GAIN_CTRL) & ISP3X_MODULE_EN) {
		dev_warn_ratelimited(rkisp2->dev,
				     "LDCH needs the gain module off, block ignored\n");
		return;
	}

	if (arg->mesh_len != rkisp2_params_mesh_len(RKISP2_PARAMS_BLOCK_LDCH,
						    sink->width, sink->height,
						    rkisp2_is_unite(rkisp2)) ||
	    !rkisp2_params_mesh_ready(params, mesh)) {
		dev_warn_ratelimited(rkisp2->dev,
				     "LDCH mesh does not fit %ux%u, block ignored\n",
				     sink->width, sink->height);
		return;
	}

	/* An unchanged mesh leaves the LUT registers alone (mesh reuse). */
	if (!mesh->live || !params->ldch_on ||
	    memcmp(mesh->buf[0][mesh->cur].vaddr, arg->mesh,
		   arg->mesh_len * sizeof(u32))) {
		buf = &mesh->buf[0][rkisp2_params_mesh_next(params, mesh)];
		memcpy(buf->vaddr, arg->mesh, arg->mesh_len * sizeof(u32));

		rkisp2_write(rkisp2, ISP3X_MI_LUT_LDCH_RD_BASE, buf->dma_addr);
		rkisp2_write(rkisp2, ISP3X_MI_LUT_LDCH_RD_H_WSIZE,
			     rkisp2_ldch_hsize(sink->width));
		rkisp2_write(rkisp2, ISP3X_MI_LUT_LDCH_RD_V_SIZE,
			     rkisp2_ldch_vsize(sink->height));
		params->ldch_exp.seq = params->apply_seq;
		mesh->live = true;
		prime = true;
	}

	if ((params->ldch_exp.flags & RKISP2_LDCH_F_TWO_STEP) &&
	    !params->ldch_on) {
		/* bit 0 in the next application: rkisp2_params_ldch_prepare() */
		params->ldch_exp.arm = true;
		return;
	}

	rkisp2_write(rkisp2, ISP3X_LDCH_STS,
		     sts | ISP3X_LDCH_EN | rkisp2_params_ldch_force(params));
	/* enable or new mesh: prime the pre-read (rkisp2_params_lut_prime()) */
	if (prime || !params->ldch_on)
		params->lut_prime = true;
	params->ldch_on = true;
}

/*
 * Bayer 3DNR. Vendor isp_bay3d_config() sets ISP3X_RAW3D_FST_FRAME when a
 * running module leaves bypass, keeps the BAY3D_CTRL enable, adds the
 * fields (bit 13 for an online stream) and writes the coefficients;
 * isp_bay3d_enable() then, from the disabled state, points every MI_BAY3D
 * channel's read and write base at its buffer, enables the module, sets the
 * MI auto/self update bits and ISP3X_RAW3D_FST_FRAME, or on disable clears
 * the enable and the 3DNR bit of ISP3X_GAIN_CTRL. One CTRL write with the
 * end state here; the bases are per core (rkisp2_write_core()).
 *
 * An enable without buffers is ignored: buf_prepare arms 3DNR (allocates
 * the buffers) before it accepts an enabled block in a running stream, so
 * only a block that could not be armed (queued while the stream started,
 * or over the memory cap at stream start) gets here unarmed. The ARMED
 * load is an acquire that pairs with rkisp2_params_bay3d_arm(), so the
 * buffer addresses read below are the ones it published.
 */
static void rkisp2_params_bay3d(struct rkisp2_params *params,
				union rkisp2_params_block block)
{
	const struct rkisp2_params_bay3d *arg = block.bay3d;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_bay3d *b3d = &params->bay3d;
	unsigned int core, i;
	bool fst = false;
	u32 ctrl, val;

	ctrl = rkisp2_read(rkisp2, ISP3X_BAY3D_CTRL);

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		if (ctrl & ISP3X_MODULE_EN) {
			rkisp2_write(rkisp2, ISP3X_BAY3D_CTRL,
				     ctrl & RKISP2_BAY3D_CTRL_FIELDS &
				     ~ISP3X_MODULE_EN);
			rkisp2_param_clear_bits(params, ISP3X_GAIN_CTRL,
						RKISP2_GAIN_BAY3D);
		}
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	/* pairs with smp_store_release() in rkisp2_params_bay3d_arm() */
	if (smp_load_acquire(&b3d->state) != RKISP2_BAY3D_ARMED) {
		dev_warn_ratelimited(rkisp2->dev,
				     "BAY3D enabled without 3DNR buffers, ignored\n");
		return;
	}

	if ((ctrl & BIT(1)) && !arg->bypass_en)
		fst = true;

	val = (ctrl & ISP3X_MODULE_EN) | RKISP2_BAY3D_BWSAVE |
	      (arg->loswitch_protect & 0x1) << 12 |
	      (arg->glbpk_en & 0x1) << 11 |
	      (arg->logaus3_bypass_en & 0x1) << 10 |
	      (arg->logaus5_bypass_en & 0x1) << 9 |
	      (arg->lomed_bypass_en & 0x1) << 8 |
	      (arg->hichnsplit_en & 0x1) << 7 |
	      (arg->hiabs_possel & 0x1) << 6 |
	      (arg->higaus_bypass_en & 0x1) << 5 |
	      (arg->himed_bypass_en & 0x1) << 4 |
	      (arg->lobypass_en & 0x1) << 3 |
	      (arg->hibypass_en & 0x1) << 2 |
	      (arg->bypass_en & 0x1) << 1;

	rkisp2_write(rkisp2, ISP3X_BAY3D_KALRATIO,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->softwgt, arg->hidif_th));
	rkisp2_write(rkisp2, ISP3X_BAY3D_GLBPK2, arg->glbpk2);
	rkisp2_write(rkisp2, ISP3X_BAY3D_WGTLMT,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->wgtlmt, arg->wgtratio));
	for (i = 0; i < RKISP2_BAY3D_XY_NUM / 2; i++) {
		rkisp2_write(rkisp2, ISP3X_BAY3D_SIG0_X0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->sig0_x[2 * i],
							arg->sig0_x[2 * i + 1]));
		rkisp2_write(rkisp2, ISP3X_BAY3D_SIG1_X0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->sig1_x[2 * i],
							arg->sig1_x[2 * i + 1]));
		rkisp2_write(rkisp2, ISP3X_BAY3D_SIG0_Y0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->sig0_y[2 * i],
							arg->sig0_y[2 * i + 1]));
		rkisp2_write(rkisp2, ISP3X_BAY3D_SIG1_Y0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->sig1_y[2 * i],
							arg->sig1_y[2 * i + 1]));
		rkisp2_write(rkisp2, ISP3X_BAY3D_SIG2_Y0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->sig2_y[2 * i],
							arg->sig2_y[2 * i + 1]));
	}

	if (!(ctrl & ISP3X_MODULE_EN)) {
		rkisp2_write(rkisp2, ISP3X_MI_BAY3D_IIR_WR_SIZE, b3d->iir_size);
		rkisp2_write(rkisp2, ISP3X_MI_BAY3D_CUR_WR_SIZE, b3d->iir_size);
		rkisp2_write(rkisp2, ISP3X_MI_BAY3D_DS_WR_SIZE, b3d->ds_size);
		for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
			rkisp2_write_core(rkisp2, core, ISP3X_MI_BAY3D_IIR_WR_BASE,
					  b3d->iir[core].dma_addr);
			rkisp2_write_core(rkisp2, core, ISP3X_MI_BAY3D_IIR_RD_BASE,
					  b3d->iir[core].dma_addr);
			rkisp2_write_core(rkisp2, core, ISP3X_MI_BAY3D_CUR_WR_BASE,
					  b3d->cur[core].dma_addr);
			rkisp2_write_core(rkisp2, core, ISP3X_MI_BAY3D_CUR_RD_BASE,
					  b3d->cur[core].dma_addr);
			rkisp2_write_core(rkisp2, core, ISP3X_MI_BAY3D_DS_WR_BASE,
					  b3d->ds[core].dma_addr);
			rkisp2_write_core(rkisp2, core, ISP3X_MI_BAY3D_DS_RD_BASE,
					  b3d->ds[core].dma_addr);
		}
		val |= ISP3X_MODULE_EN;
		rkisp2_param_set_bits(params, ISP3X_MI_WR_CTRL2,
				      RKISP2_BAY3D_MI_UPD);
		fst = true;
	}

	rkisp2_write(rkisp2, ISP3X_BAY3D_CTRL, val);

	if (fst)
		rkisp2_param_set_bits(params, ISP3X_ISP_CTRL1,
				      ISP3X_RAW3D_FST_FRAME);
}

/*
 * Whether the ISP input carries two exposures of every frame for the HDR
 * merge to combine: only in the two-exposure readback (rkisp2-dmarx.c
 * rawrd_hdr_x2, vendor HDR_RDBK_FRAME2), where every read takes a long and
 * a short raw buffer. The normal stream (VICAP to rawrd0, one exposure)
 * never does. Before rawrd starts (the ISP start applies the first params
 * buffer first) it follows the module parameter. rkisp2_params_hdrmge() is
 * the only user.
 */
static bool rkisp2_hdr_two_exposures(struct rkisp2_device *rkisp2)
{
	return rkisp2_dmarx_hdr_x2(rkisp2);
}

/* The GAIN_CTRL read-modify-write of the merge, minus the status bit. */
static void rkisp2_params_hdrmge_gain(struct rkisp2_params *params, bool on)
{
	u32 val = rkisp2_read(params->rkisp2, ISP3X_GAIN_CTRL) &
		  ~RKISP2_GAIN_CTRL_STATUS;

	if (on)
		val |= RKISP2_GAIN_HDRMGE | ISP3X_MODULE_EN;
	else
		val &= ~RKISP2_GAIN_HDRMGE;
	rkisp2_write(params->rkisp2, ISP3X_GAIN_CTRL, val);
}

/*
 * HDR merge. Vendor isp_hdrmge_config() (isp_params_v3x.c:2565-2614)
 * writes the coefficients; vendor's isp_hdrmge_enable() is empty on ISP30
 * (:2616-2619). The enable and the exposure mode are written by the CSI
 * setup of an HDR stream (csi.c:333-358) and vendor's isp_gain_enable()
 * then adds RKISP2_GAIN_HDRMGE to ISP3X_GAIN_CTRL (:3575-3576). Nothing
 * here may do that on a single exposure: the merge would combine the frame
 * with itself, a wrong image that looks like a successful enable.
 *
 * So the coefficients are always programmed. When rkisp2_hdr_two_exposures()
 * says the ISP is fed two exposures, the module is on in X2 mode whatever
 * the block says (the input mode needs it; each read also enforces it,
 * rkisp2_params_hdrmge_rdbk_x2()), and an enabled block adds the gain bit
 * unless LDCH is on (gain is refused while LDCH is on). With one exposure
 * the module is left disabled and the driver logs once per stream. The
 * block is accepted either way. Disable clears the gain bit, and the enable
 * with one exposure, and leaves the coefficients. Both cores get
 * everything: no coordinates here.
 */
static void rkisp2_params_hdrmge(struct rkisp2_params *params,
				 union rkisp2_params_block block)
{
	const struct rkisp2_params_hdrmge *arg = block.hdrmge;
	struct rkisp2_device *rkisp2 = params->rkisp2;
	bool two, merge;
	unsigned int i;
	u32 ctrl;

	if (block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_DISABLE) {
		params->hdrmge_want = false;
		/*
		 * Two exposures keep the module in X2 mode (the input mode
		 * needs it, rkisp2_params_hdrmge_rdbk_x2()); only the gain bit
		 * goes.
		 */
		if (!rkisp2_hdr_two_exposures(rkisp2))
			params->hdrmge_ctrl &= ~RKISP2_HDRMGE_EN;
		rkisp2_write(rkisp2, ISP3X_HDRMGE_CTRL, params->hdrmge_ctrl);
		if (params->hdrmge_on)
			rkisp2_params_hdrmge_gain(params, false);
		params->hdrmge_on = false;
		return;
	}

	if (!(block.header->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
		return;

	rkisp2_write(rkisp2, ISP3X_HDRMGE_GAIN0,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->gain0, arg->gain0_inv));
	rkisp2_write(rkisp2, ISP3X_HDRMGE_GAIN1,
		     RKISP2_CIF_ISP_PACK_2SHORT(arg->gain1, arg->gain1_inv));
	rkisp2_write(rkisp2, ISP3X_HDRMGE_GAIN2, arg->gain2);

	rkisp2_write(rkisp2, ISP3X_HDRMGE_LIGHTZ,
		     RKISP2_CIF_ISP_PACK_4BYTE(arg->ms_diff_0p8,
					       arg->ms_diff_0p15,
					       arg->lm_diff_0p9,
					       arg->lm_diff_0p15));
	rkisp2_write(rkisp2, ISP3X_HDRMGE_MS_DIFF,
		     (arg->ms_scl & 0x7ff) |
		     (arg->ms_thd0 & 0x3ff) << 12 |
		     (u32)(arg->ms_thd1 & 0x3ff) << 22);
	rkisp2_write(rkisp2, ISP3X_HDRMGE_LM_DIFF,
		     (arg->lm_scl & 0x7ff) |
		     (arg->lm_thd0 & 0x3ff) << 12 |
		     (u32)(arg->lm_thd1 & 0x3ff) << 22);

	for (i = 0; i < RKISP2_HDRMGE_CURVE_NUM; i++) {
		rkisp2_write(rkisp2, ISP3X_HDRMGE_DIFF_Y0 + 4 * i,
			     RKISP2_CIF_ISP_PACK_2SHORT(arg->curve_0[i],
							arg->curve_1[i]));
		rkisp2_write(rkisp2, ISP3X_HDRMGE_OVER_Y0 + 4 * i, arg->e_y[i]);
	}

	two = rkisp2_hdr_two_exposures(rkisp2);
	merge = two && !rkisp2_params_ldch_active(params);
	params->hdrmge_want = true;

	/*
	 * With two exposures the module is on in X2 mode even while LDCH
	 * refuses the gain bit: vendor sets it from the input mode alone.
	 */
	ctrl = arg->s_base ? RKISP2_HDRMGE_S_BASE : 0;
	if (two)
		ctrl |= RKISP2_HDRMGE_EN | RKISP2_HDRMGE_MODE_X2;
	params->hdrmge_ctrl = ctrl;
	rkisp2_write(rkisp2, ISP3X_HDRMGE_CTRL, ctrl);

	if (merge || params->hdrmge_on)
		rkisp2_params_hdrmge_gain(params, merge);
	params->hdrmge_on = merge;

	if (!merge && !params->hdrmge_logged) {
		params->hdrmge_logged = true;
		dev_info(rkisp2->dev,
			 "hdrmge: %s, module left disabled\n",
			 two ? "LDCH is on" : "the ISP is fed one exposure");
	}
}

/*
 * Force the shadow update of a params application (ISP_CFG_UPD).
 *
 * LDCH pre-reads its mesh when it is enabled and the ISP gets a forced
 * update, and again at frame end. Vendor forces an update for every frame
 * only for several sensors sharing an ISP, and there, after ISP_CFG_UPD, it
 * waits 50 us for the pre-read and clears LDCH_STS bits 0 and 31 so the
 * frame end does not start a second read (rkisp_trigger_read_back(),
 * rkisp.c:929-941; its single-sensor path never forces an update while
 * streaming). This driver forces an update for every params buffer, so it
 * does the same whenever LDCH is on: bit 0 is set again for the update and
 * cleared once the pre-read had its time. A frame end without a params
 * buffer then leaves LDCH off for that frame rather than letting it read
 * twice. On the board, a second LDCH update without this stopped the ISP
 * one frame after LDCH was enabled (phase4a2 ldch-on).
 */
static void rkisp2_params_cfg_upd(struct rkisp2_params *params)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_ldch_exp *x = &params->ldch_exp;
	bool guard = params->ldch_on && (x->flags & RKISP2_LDCH_F_GUARD);
	u32 sts = 0;

	if (params->ldch_on || x->seq == params->apply_seq)
		x->forced++;
	params->cac_trace.cfg_upd++;

	if (guard) {
		sts = rkisp2_read(rkisp2, ISP3X_LDCH_STS) &
		      ~(RKISP2_LDCH_STS_STATUS | ISP3X_LDCH_EN);
		rkisp2_write(rkisp2, ISP3X_LDCH_STS, sts | ISP3X_LDCH_EN);
	}

	rkisp2_param_set_bits(params, RKISP2_CIF_ISP_CTRL,
			      RKISP2_CIF_ISP_CTRL_ISP_CFG_UPD);

	if (guard) {
		udelay(RKISP2_LDCH_PREREAD_US);
		if (x->flags & RKISP2_LDCH_F_RMW)
			sts = rkisp2_read(rkisp2, ISP3X_LDCH_STS) &
			      ~(ISP3X_LDCH_EN | ISP3X_LDCH_FORCE_UPD);
		rkisp2_write(rkisp2, ISP3X_LDCH_STS, sts);
	}
}

/*
 * Two-exposure readback, before every read (rkisp2_rdbk_kick(), dmarx->lock
 * held, the ISP idle): input mode 5 needs the merge in X2 mode. Vendor sets
 * HDRMGE_CTRL EN|MODE_FRAMEX2 from the input mode in the CSI setup and in
 * every readback trigger (csi.c:639-662, rkisp.c:752-776), never from the
 * params, which only change s_base (isp_params_v3x.c:2583-2588). Here the
 * first params buffer is usually applied before rawrd starts, and a stream
 * may have no HDRMGE block at all, so the read sets the mode itself. The
 * gain bit follows when the last block enabled the merge and LDCH is off.
 * A change forces the shadow update, as vendor's mode change does
 * (rkisp.c:773-777, :921-924).
 */
void rkisp2_params_hdrmge_rdbk_x2(struct rkisp2_params *params)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	u32 ctrl = params->hdrmge_ctrl | RKISP2_HDRMGE_EN |
		   RKISP2_HDRMGE_MODE_X2;
	bool merge = params->hdrmge_want && !rkisp2_params_ldch_active(params);

	if (ctrl == params->hdrmge_ctrl && merge == params->hdrmge_on)
		return;

	params->hdrmge_ctrl = ctrl;
	rkisp2_write(rkisp2, ISP3X_HDRMGE_CTRL, ctrl);
	if (merge || params->hdrmge_on)
		rkisp2_params_hdrmge_gain(params, merge);
	params->hdrmge_on = merge;
	rkisp2_params_cfg_upd(params);
}

/*
 * Prime the CAC/LDCH mesh pre-read (module parameter lut_prime): the update
 * of this application latched the module enable and the mesh base (@upd;
 * forced now if the application had left it to the latch), and a second
 * forced update, with EN already in the shadow, arms the pre-read. Then
 * wait for the LUT fetch to end (ISP_RIS FETCH_LUT_END, cleared first), at
 * most RKISP2_LUT_PRIME_US, so the next read starts on a loaded mesh. With
 * the LDCH guard (ldch_mode GUARD) each update pulses LDCH_STS bit 0 itself.
 */
static void rkisp2_params_lut_prime(struct rkisp2_params *params, bool upd)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_lut_prime *p = &params->prime;
	unsigned int us = 0;
	bool done;

	if (!upd) {
		rkisp2_params_cfg_upd(params);
		p->extra++;
	}

	rkisp2_write(rkisp2, RKISP2_CIF_ISP_ICR, ISP3X_FETCH_LUT_END);
	rkisp2_params_cfg_upd(params);
	for (;;) {
		done = rkisp2_read(rkisp2, RKISP2_CIF_ISP_RIS) &
		       ISP3X_FETCH_LUT_END;
		if (done || us >= RKISP2_LUT_PRIME_US)
			break;
		udelay(RKISP2_LUT_PRIME_STEP_US);
		us += RKISP2_LUT_PRIME_STEP_US;
	}

	p->n++;
	if (done)
		p->fetched++;
	p->frame = rkisp2->isp.frame_sequence;
	p->us = us;
	p->cac = rkisp2_read(rkisp2, ISP3X_CAC_CTRL);
	p->ldch = rkisp2_read(rkisp2, ISP3X_LDCH_STS);
}

/*
 * Two-step LDCH enable (ldch_mode flag TWO_STEP): the previous application
 * programmed the mesh with LDCH off; set the enable now, at the start of the
 * next frame-end application, before its blocks. A set MAP_ERR is written
 * back first (write-1-to-clear attempt), and only when it reads set.
 */
static void rkisp2_params_ldch_prepare(struct rkisp2_params *params)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_ldch_exp *x = &params->ldch_exp;
	u32 sts;

	if (!x->arm)
		return;

	x->arm = false;
	sts = rkisp2_read(rkisp2, ISP3X_LDCH_STS);
	if (sts & ISP3X_LDCH_MAP_ERR)
		rkisp2_write(rkisp2, ISP3X_LDCH_STS,
			     (sts & ~(RKISP2_LDCH_STS_STATUS | ISP3X_LDCH_EN)) |
			     ISP3X_LDCH_MAP_ERR);
	rkisp2_write(rkisp2, ISP3X_LDCH_STS,
		     (sts & ~RKISP2_LDCH_STS_STATUS) | ISP3X_LDCH_EN |
		     rkisp2_params_ldch_force(params));
	params->ldch_on = true;
	params->lut_prime = true;
	x->seq = params->apply_seq;
}

/*
 * End of a params application (ldch_mode flag SMALL): undo the big mode bits
 * the HIST_BIG or CAC handler set, before the shadow update, so the stream
 * runs in vendor's small mode at sizes where vendor never sets them.
 */
static void rkisp2_params_ldch_finish(struct rkisp2_params *params)
{
	if (params->ldch_exp.small &&
	    rkisp2_read(params->rkisp2, ISP3X_ISP_CTRL1) & RKISP2_BIGMODE_BITS)
		rkisp2_param_clear_bits(params, ISP3X_ISP_CTRL1,
					RKISP2_BIGMODE_BITS);
}

/*
 * Whether this params application leaves its writes to the frame-boundary
 * latch instead of forcing the shadow update (ldch_mode flags LATCH_*).
 * @was_on: LDCH was on before the application.
 */
static bool rkisp2_params_ldch_skip_upd(struct rkisp2_params *params,
					bool was_on)
{
	struct rkisp2_ldch_exp *x = &params->ldch_exp;

	if (((x->flags & RKISP2_LDCH_F_LATCH_CHANGE) &&
	     x->seq == params->apply_seq) ||
	    ((x->flags & RKISP2_LDCH_F_LATCH_ON) && was_on)) {
		x->latched++;
		return true;
	}
	return false;
}

static void rkisp2_params_configure(struct rkisp2_params *params,
				    struct rkisp2_params_buffer *buf,
				    enum rkisp2_params_configure_priority prio)
{
	struct v4l2_isp_params_buffer *cfg;
	const struct rkisp2_params_block_handler_info *info;
	size_t block_offset = 0;
	size_t max_offset;
	bool ldch_was_on = params->ldch_on;
	bool upd = false;

	buf->vb.sequence = params->rkisp2->isp.frame_sequence + 1;
	cfg = buf->cfg;
	params->apply_seq++;
	if (prio == RKISP2_PARAMS_CONFIG_PRIO_NONE)
		rkisp2_params_ldch_prepare(params);

	max_offset = cfg->data_size;

	/* Walk the list of parameter blocks and process them. */
	while (max_offset && block_offset < max_offset) {
		union rkisp2_params_block block;

		/* \todo Check if we want to avoid this copy */
		block.data = &cfg->data[block_offset];

		block_offset += block.header->size;

		info = &rkisp2_params_handlers[block.header->type];

		if (prio != RKISP2_PARAMS_CONFIG_PRIO_NONE &&
		    prio != info->priority)
			continue;

		info->handler(params, block);
	}

	rkisp2_params_ldch_finish(params);

	/*
	 * Update the shadow registers immediately, unless the ISP is idle
	 * between two readback frames (the next frame start latches them) or
	 * an LDCH mode says not to.
	 */
	if (params->rdbk_latch) {
		params->rdbk_latched++;
	} else if (!rkisp2_params_ldch_skip_upd(params, ldch_was_on)) {
		rkisp2_params_cfg_upd(params);
		upd = true;
	}

	/*
	 * CAC/LDCH enabled or a new mesh: prime the pre-read, only between
	 * frames (not for the stream-start parameters, which vendor applies
	 * the same way before the ISP starts).
	 */
	if (params->lut_prime) {
		params->lut_prime = false;
		if (prio == RKISP2_PARAMS_CONFIG_PRIO_NONE &&
		    READ_ONCE(lut_prime))
			rkisp2_params_lut_prime(params, upd);
	}

	if (prio == RKISP2_PARAMS_CONFIG_PRIO_NONE)
		vb2_buffer_done(&buf->vb.vb2_buf, VB2_BUF_STATE_DONE);
}

/*
 * First-frame bits in ISP_CTRL1. A handler sets one when it turns its module
 * on (vendor isp_<module>_enable()); vendor rkisp_params_clear_fstflg() clears
 * them at every frame end, before the next params buffer is applied.
 */
#define RKISP2_PARAMS_FST_FRAME_BITS \
	(ISP3X_YNR_FST_FRAME | ISP3X_ADRC_FST_FRAME | \
	 ISP3X_DHAZ_FST_FRAME | ISP3X_CNR_FST_FRAME | \
	 ISP3X_RAW3D_FST_FRAME)

/*
 * LDCH experiments: sample LDCH_STS at every frame end while LDCH is on or
 * armed, before the next params buffer is applied, and report the first
 * MAP_ERR (bit 29) of the stream. On the board the stall came without any
 * kernel message; this shows whether MAP_ERR was already set at the end of
 * the last frame that completed. Debugfs regs/ldch prints the samples.
 */
static void rkisp2_params_ldch_sample(struct rkisp2_params *params, bool wd)
{
	struct rkisp2_ldch_exp *x = &params->ldch_exp;
	u32 frame, sts;

	if (!params->ldch_on && !x->arm)
		return;

	frame = params->rkisp2->isp.frame_sequence;
	sts = rkisp2_read(params->rkisp2, ISP3X_LDCH_STS);
	x->trace[x->trace_n % RKISP2_LDCH_TRACE_LEN].frame = frame;
	x->trace[x->trace_n % RKISP2_LDCH_TRACE_LEN].sts = sts;
	x->trace_n++;

	if (!(sts & ISP3X_LDCH_MAP_ERR))
		return;
	if (!wd && (x->flags & RKISP2_LDCH_F_CLR_ERR)) {
		rkisp2_write(params->rkisp2, ISP3X_LDCH_STS,
			     sts & ~ISP3X_LDCH_FORCE_UPD);
		x->map_clr++;
	}
	if (!x->map_err++) {
		x->map_err_frame = frame;
		dev_warn(params->rkisp2->dev,
			 "LDCH MAP_ERR %s frame %u (LDCH_STS 0x%08x, ldch_mode %u)\n",
			 wd ? "in the stalled" : "at the end of", frame, sts,
			 x->mode);
	}
}

static void rkisp2_params_ldch_isr(struct rkisp2_params *params)
{
	rkisp2_params_ldch_sample(params, false);
}

/*
 * Readback watchdog fired on a frame that did not end (dmarx->lock held):
 * sample LDCH_STS too. The stall frame never reaches the frame-end sample,
 * so MAP_ERR set inside it was never counted (ldch_updates map_err 0 with
 * LDCH_STS 0xe000000x in every stall dump). No write-back here.
 */
void rkisp2_params_ldch_wd(struct rkisp2_params *params)
{
	rkisp2_params_ldch_sample(params, true);
}

/*
 * Frame end: apply the next params buffer. @idle: called at the readback
 * idle point, no frame in flight (rkisp2_dmarx_isp_frame_end()); otherwise
 * at the ISP FRAME of a stream without readback.
 */
void rkisp2_params_isr(struct rkisp2_params *params, bool idle)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_params_buffer *buf;
	bool cac = params->cac.live;
	u32 fst, upd = params->cac_trace.cfg_upd, cac_ctrl = 0, what;

	rkisp2_params_ldch_isr(params);
	/* CAC stall trace: only while CAC is on (no extra MMIO otherwise) */
	if (cac)
		cac_ctrl = rkisp2_read(rkisp2, ISP3X_CAC_CTRL);

	fst = rkisp2_read(params->rkisp2, ISP3X_ISP_CTRL1) &
	      RKISP2_PARAMS_FST_FRAME_BITS;
	if (fst)
		rkisp2_param_clear_bits(params, ISP3X_ISP_CTRL1, fst);

	spin_lock(&params->buf_lock);
	buf = list_first_entry_or_null(&params->params,
				       struct rkisp2_params_buffer, queue);
	if (buf)
		list_del(&buf->queue);
	spin_unlock(&params->buf_lock);

	if (buf) {
		/*
		 * Readback idle point: force the update unless
		 * rawrd_force_upd=N (an experiment). The LDCH experiment always
		 * keeps it: the ldch_mode policies are defined against the
		 * forced update.
		 */
		params->rdbk_latch = idle && !READ_ONCE(rawrd_force_upd) &&
				     !READ_ONCE(ldch_experimental);
		rkisp2_params_configure(params, buf,
					RKISP2_PARAMS_CONFIG_PRIO_NONE);
		params->rdbk_latch = false;
	}

	if (!cac || !params->cac.live)
		return;
	what = RKISP2_CAC_EV_FRAME_END | (idle ? RKISP2_CAC_EV_IDLE : 0) |
	       (buf ? RKISP2_CAC_EV_APPLIED : 0) |
	       (params->cac_trace.cfg_upd != upd ? RKISP2_CAC_EV_FORCED : 0);
	rkisp2_cac_trace(params, what, cac_ctrl,
			 rkisp2_read(rkisp2, ISP3X_CAC_CTRL),
			 rkisp2_read(rkisp2, ISP3X_ISP_CTRL1),
			 rkisp2_read(rkisp2, RKISP2_CIF_ISP_FLAGS_SHD));
}

/*
 * Readback watchdog fired on a frame that did not end (dmarx->lock held,
 * stream still running): snapshot CAC and the frame state into the CAC
 * stall trace. Nothing while CAC is off.
 */
void rkisp2_params_cac_trace_wd(struct rkisp2_params *params)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;

	if (!params->cac.live)
		return;
	rkisp2_cac_trace(params, RKISP2_CAC_EV_WATCHDOG,
			 rkisp2_read(rkisp2, ISP3X_CAC_CTRL),
			 rkisp2_read(rkisp2, RKISP2_CIF_ISP_RIS),
			 rkisp2_read(rkisp2, RKISP2_CIF_MI_RIS),
			 rkisp2_read(rkisp2, RKISP2_CIF_MI_STATUS));
}

/*
 * Stream start: latch ldch_mode for this stream. Only with
 * ldch_experimental=1 on a single ISP; otherwise LDCH is refused at QBUF
 * (or in dual-ISP mode) and mode 0 changes nothing.
 */
static void rkisp2_params_ldch_start(struct rkisp2_params *params,
				     const struct v4l2_mbus_framefmt *sink)
{
	struct rkisp2_ldch_exp *x = &params->ldch_exp;
	bool lx = READ_ONCE(ldch_experimental);
	u32 mode = 0;

	if (lx && !rkisp2_is_unite(params->rkisp2))
		mode = min_t(u32, READ_ONCE(ldch_mode), RKISP2_LDCH_MODE_MAX);

	memset(x, 0, sizeof(*x));
	x->mode = mode;
	x->flags = rkisp2_ldch_mode_flags(mode);
	x->small = (x->flags & RKISP2_LDCH_F_SMALL) &&
		   sink->width <= RKISP2_BIGMODE_WIDTH &&
		   sink->width * sink->height <= RKISP2_BIGMODE_SIZE;
	if (lx)
		dev_info(params->rkisp2->dev,
			 "LDCH experimental: ldch_mode %u (flags 0x%x) for %ux%u\n",
			 mode, x->flags, sink->width, sink->height);
}

void rkisp2_params_pre_configure(struct rkisp2_params *params,
				 enum rkisp2_fmt_raw_pat_type bayer_pat,
				 const struct v4l2_mbus_framefmt *sink_frm,
				 const struct v4l2_mbus_framefmt *mp_src_frm,
				 const struct v4l2_mbus_framefmt *sp_src_frm)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_params_buffer *buf;

	/* Save configuration information that params requires */

	params->raw_type = bayer_pat;
	/*
	 * Start from the negotiated source range (which rkisp2_config_isp()
	 * also uses for the CSM full-range bits). A CGC block in this or a
	 * later buffer can still override it for CPROC and IE.
	 */
	params->quantization = mp_src_frm->quantization;
	/* Phase 3 stats blocks appear again once a block enables them. */
	params->meas_stats = 0;
	params->meas_3a = 0;
	params->afaemode = false;
	params->af_grid = false;
	/*
	 * LDCH starts off in every stream: the mesh sizes belong to the sink
	 * of the stream that enabled it. A block queued for this stream
	 * enables it again.
	 */
	params->ldch_on = false;
	/* Both meshes are programmed again by their first block. */
	params->ldch.live = false;
	params->cac.live = false;
	memset(&params->cac_trace, 0, sizeof(params->cac_trace));
	memset(&params->prime, 0, sizeof(params->prime));
	params->lut_prime = false;
	/*
	 * HDR merge starts off in every stream, as vendor's CSI setup writes
	 * the merge control for the input mode it finds (0 for one exposure).
	 */
	params->hdrmge_ctrl = 0;
	params->hdrmge_on = false;
	params->hdrmge_want = false;
	params->hdrmge_logged = false;
	rkisp2_write(rkisp2, ISP3X_HDRMGE_CTRL, 0);
	rkisp2_write(rkisp2, ISP3X_LDCH_STS,
		     rkisp2_read(rkisp2, ISP3X_LDCH_STS) &
		     ~(RKISP2_LDCH_STS_STATUS | ISP3X_LDCH_EN));
	rkisp2_params_ldch_start(params, sink_frm);

	rkisp2_resizer_pre_configure(rkisp2, sink_frm, mp_src_frm, sp_src_frm);

	spin_lock_irq(&params->buf_lock);
	buf = list_first_entry_or_null(&params->params,
				       struct rkisp2_params_buffer, queue);
	spin_unlock_irq(&params->buf_lock);

	if (!buf) {
		/*
		 * Initialize crop in the event that are no pre-queued
		 * parameter buffers
		 */
		rkisp2_params_crop_init(params);
		return;
	}

	rkisp2_params_configure(params, buf, RKISP2_PARAMS_CONFIG_PRIO_PRE);
}

void rkisp2_params_post_configure(struct rkisp2_params *params)
{
	struct rkisp2_params_buffer *buf;

	spin_lock_irq(&params->buf_lock);
	buf = list_first_entry_or_null(&params->params,
				       struct rkisp2_params_buffer, queue);
	if (buf)
		list_del(&buf->queue);
	spin_unlock_irq(&params->buf_lock);

	if (!buf)
		return;

	rkisp2_params_configure(params, buf, RKISP2_PARAMS_CONFIG_PRIO_POST);

	/*
	 * The stream-start buffer is fully applied now (PRE blocks in
	 * pre_configure, POST blocks here) and off the list: hand it back.
	 * rkisp2_params_configure() completes only PRIO_NONE buffers, so
	 * without this a params buffer queued before STREAMON stayed active
	 * until STREAMOFF (vb2 "leaving buffer 0 in active state"), as upstream
	 * rkisp1_params_post_configure() avoids by completing it.
	 */
	vb2_buffer_done(&buf->vb.vb2_buf, VB2_BUF_STATE_DONE);
}

/*
 * Bayer 3DNR buffer lifetime. Sizes as vendor rkisp_alloc_internal_buf():
 * the core input aligned to 16 (the left, wider core in dual-ISP mode; both
 * cores get the same sizes), IIR and current-frame buffers of
 * (w + w / 8) * h * 2 bytes, a downscaled buffer of 2 * w * h / 64.
 */
static void rkisp2_bay3d_sizes(const struct rkisp2_device *rkisp2, u32 width,
			       u32 height, u32 *iir, u32 *ds)
{
	u32 w = ALIGN(rkisp2_core_width(rkisp2, 0, width), 16);
	u32 h = ALIGN(height, 16);

	*iir = ALIGN((w + w / 8) * h * 2, 16);
	*ds = 2 * ALIGN(w * h / 64, 16);
}

static void rkisp2_bay3d_free_buf(struct rkisp2_device *rkisp2,
				  struct rkisp2_dummy_buffer *buf)
{
	if (buf->vaddr)
		dma_free_attrs(rkisp2->dev, buf->size, buf->vaddr,
			       buf->dma_addr, DMA_ATTR_NO_KERNEL_MAPPING);
	buf->vaddr = NULL;
}

static void rkisp2_params_bay3d_free(struct rkisp2_params *params)
{
	struct rkisp2_bay3d *b3d = &params->bay3d;
	unsigned int core;

	for (core = 0; core < ARRAY_SIZE(b3d->iir); core++) {
		rkisp2_bay3d_free_buf(params->rkisp2, &b3d->iir[core]);
		rkisp2_bay3d_free_buf(params->rkisp2, &b3d->cur[core]);
		rkisp2_bay3d_free_buf(params->rkisp2, &b3d->ds[core]);
	}
}

static int rkisp2_bay3d_alloc_buf(struct rkisp2_device *rkisp2,
				  struct rkisp2_dummy_buffer *buf, u32 size)
{
	buf->size = size;
	/* The CPU never touches them: no kernel mapping, as the dummy buffer. */
	buf->vaddr = dma_alloc_attrs(rkisp2->dev, size, &buf->dma_addr,
				     GFP_KERNEL, DMA_ATTR_NO_KERNEL_MAPPING);
	return buf->vaddr ? 0 : -ENOMEM;
}

/* All buffers of every core, or none (everything allocated is freed). */
static int rkisp2_params_bay3d_alloc(struct rkisp2_params *params,
				     u32 width, u32 height)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_bay3d *b3d = &params->bay3d;
	unsigned int core;

	memset(b3d->iir, 0, sizeof(b3d->iir));
	memset(b3d->cur, 0, sizeof(b3d->cur));
	memset(b3d->ds, 0, sizeof(b3d->ds));
	rkisp2_bay3d_sizes(rkisp2, width, height, &b3d->iir_size,
			   &b3d->ds_size);

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		if (rkisp2_bay3d_alloc_buf(rkisp2, &b3d->iir[core], b3d->iir_size) ||
		    rkisp2_bay3d_alloc_buf(rkisp2, &b3d->cur[core], b3d->iir_size) ||
		    rkisp2_bay3d_alloc_buf(rkisp2, &b3d->ds[core], b3d->ds_size)) {
			rkisp2_params_bay3d_free(params);
			return -ENOMEM;
		}
	}
	return 0;
}

/* The buffer enables BAY3D (it was validated in buf_prepare). */
static bool rkisp2_params_has_bay3d(const struct v4l2_isp_params_buffer *cfg)
{
	size_t offset = 0;

	while (offset < cfg->data_size) {
		const struct v4l2_isp_params_block_header *hdr =
			(const void *)&cfg->data[offset];

		if (hdr->type == RKISP2_PARAMS_BLOCK_BAY3D &&
		    (hdr->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
			return true;
		offset += hdr->size;
	}
	return false;
}

/*
 * Arm 3DNR for the running stream's sink: allocate every buffer of every
 * core (or none) and publish ARMED with a release store, so the interrupt
 * path that sees ARMED also sees the buffer addresses. Process context,
 * b3d->lock held. Refused (-EINVAL) above the bay3d_max_mib memory cap,
 * -ENOMEM if an allocation fails; the state is then unchanged.
 */
static int rkisp2_params_bay3d_arm(struct rkisp2_params *params)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_bay3d *b3d = &params->bay3d;
	u32 iir, ds;
	u64 total;
	int ret;

	rkisp2_bay3d_sizes(rkisp2, b3d->width, b3d->height, &iir, &ds);
	total = (2ULL * iir + ds) * rkisp2_num_cores(rkisp2);
	if (total > (u64)bay3d_max_mib << 20) {
		dev_warn_ratelimited(rkisp2->dev,
				     "Bayer 3DNR for %ux%u needs %llu bytes, over the bay3d_max_mib=%u MiB cap: rejected (raise it with the module option bay3d_max_mib, e.g. in /etc/modprobe.d, and reboot)\n",
				     b3d->width, b3d->height, total, bay3d_max_mib);
		return -EINVAL;
	}

	ret = rkisp2_params_bay3d_alloc(params, b3d->width, b3d->height);
	if (ret) {
		dev_err_ratelimited(rkisp2->dev,
				    "no Bayer 3DNR buffers for %ux%u\n",
				    b3d->width, b3d->height);
		return ret;
	}

	dev_info(rkisp2->dev, "Bayer 3DNR armed: %u + %u + %u bytes x %u core(s)\n",
		 b3d->iir_size, b3d->iir_size, b3d->ds_size,
		 rkisp2_num_cores(rkisp2));
	/* the buffers above are visible before ARMED (rkisp2_params_bay3d()) */
	smp_store_release(&b3d->state, RKISP2_BAY3D_ARMED);
	return 0;
}

/*
 * buf_prepare of a params buffer with an enabled BAY3D block. Before a
 * stream (IDLE) the block is accepted and the stream start arms 3DNR; in a
 * running Bayer stream without buffers (DORMANT) it is armed now; with a
 * non-Bayer input (OFF) the block is rejected.
 */
static int rkisp2_params_bay3d_request(struct rkisp2_params *params)
{
	struct rkisp2_bay3d *b3d = &params->bay3d;
	int ret = 0;

	mutex_lock(&b3d->lock);
	switch (b3d->state) {
	case RKISP2_BAY3D_DORMANT:
		ret = rkisp2_params_bay3d_arm(params);
		break;
	case RKISP2_BAY3D_OFF:
		dev_dbg(params->rkisp2->dev,
			"BAY3D enable in a stream without Bayer input\n");
		ret = -EINVAL;
		break;
	default:
		break;
	}
	mutex_unlock(&b3d->lock);
	return ret;
}

static void __rkisp2_params_bay3d_stop(struct rkisp2_params *params);

/*
 * Stream start, before rkisp2_params_pre_configure(), with the ISP stopped
 * and its interrupt quiet. A non-Bayer input gets no 3DNR (OFF). Otherwise
 * 3DNR is armed now if a params buffer already queued enables BAY3D, and
 * failing to allocate then fails the stream start; else it stays DORMANT
 * until buf_prepare sees the first enabled block. The module is turned off
 * in every case, so a first enable always programs this stream's buffers
 * (an enable left over from an earlier stream would point at freed memory).
 */
int rkisp2_params_bay3d_start(struct rkisp2_params *params,
			      const struct v4l2_mbus_framefmt *sink_frm,
			      bool bayer)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_bay3d *b3d = &params->bay3d;
	struct rkisp2_params_buffer *buf;
	bool wanted = false;
	int ret = 0;

	mutex_lock(&b3d->lock);
	if (WARN_ON(b3d->state == RKISP2_BAY3D_ARMED))
		__rkisp2_params_bay3d_stop(params);

	rkisp2_write(rkisp2, ISP3X_BAY3D_CTRL,
		     rkisp2_read(rkisp2, ISP3X_BAY3D_CTRL) &
		     RKISP2_BAY3D_CTRL_FIELDS & ~ISP3X_MODULE_EN);
	rkisp2_param_clear_bits(params, ISP3X_GAIN_CTRL, RKISP2_GAIN_BAY3D);

	b3d->width = sink_frm->width;
	b3d->height = sink_frm->height;
	if (!bayer) {
		WRITE_ONCE(b3d->state, RKISP2_BAY3D_OFF);
		goto out;
	}

	spin_lock_irq(&params->buf_lock);
	list_for_each_entry(buf, &params->params, queue) {
		if (rkisp2_params_has_bay3d(buf->cfg)) {
			wanted = true;
			break;
		}
	}
	spin_unlock_irq(&params->buf_lock);

	WRITE_ONCE(b3d->state, RKISP2_BAY3D_DORMANT);
	if (wanted) {
		ret = rkisp2_params_bay3d_arm(params);
		if (ret == -ENOMEM) {
			dev_err(rkisp2->dev, "stream not started\n");
			WRITE_ONCE(b3d->state, RKISP2_BAY3D_IDLE);
		} else {
			/* over the cap: the queued block is ignored, not fatal */
			ret = 0;
		}
	}
out:
	mutex_unlock(&b3d->lock);
	return ret;
}

/*
 * Stream stop (and the stream start error paths), after rkisp2_isp_stop():
 * the ISP is disabled and soft reset and its interrupt was synchronized, so
 * nothing programs BAY3D any more. Turn the module and its MI channels off,
 * give the MI a settle time, then free the memory. A userspace disable
 * keeps the buffers until here: the frame the hardware is finishing may
 * still write them, and a later enable reuses them.
 */
void rkisp2_params_bay3d_stop(struct rkisp2_params *params)
{
	mutex_lock(&params->bay3d.lock);
	__rkisp2_params_bay3d_stop(params);
	mutex_unlock(&params->bay3d.lock);
}

static void __rkisp2_params_bay3d_stop(struct rkisp2_params *params)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	struct rkisp2_bay3d *b3d = &params->bay3d;
	bool armed = b3d->state == RKISP2_BAY3D_ARMED;

	WRITE_ONCE(b3d->state, RKISP2_BAY3D_IDLE);
	if (!armed)
		return;

	rkisp2_write(rkisp2, ISP3X_BAY3D_CTRL, 0);
	rkisp2_param_clear_bits(params, ISP3X_MI_WR_CTRL2, RKISP2_BAY3D_MI_UPD);
	rkisp2_param_clear_bits(params, ISP3X_GAIN_CTRL, RKISP2_GAIN_BAY3D);
	rkisp2_read(rkisp2, ISP3X_BAY3D_CTRL);
	msleep(RKISP2_BAY3D_SETTLE_MS);

	rkisp2_params_bay3d_free(params);
	dev_info(rkisp2->dev, "Bayer 3DNR buffers freed\n");
}

/*** V4L2 ***/

static int rkisp2_params_enum_fmt_meta_out(struct file *file, void *fh,
					   struct v4l2_fmtdesc *f)
{
	if (f->index)
		return -EINVAL;

	if (f->mbus_code && f->mbus_code != MEDIA_BUS_FMT_METADATA_FIXED)
		return -EINVAL;

	f->pixelformat = V4L2_META_FMT_RKISP2_PARAMS;
	/*
	 * Stock videodev has no description for this fourcc and warns with a
	 * backtrace on every enumeration. Kernels that know it overwrite this.
	 */
	strscpy(f->description, "Rockchip ISP2 3A Parameters",
		sizeof(f->description));

	return 0;
}

static int rkisp2_params_g_fmt_meta_out(struct file *file, void *fh,
					struct v4l2_format *f)
{

	static const struct v4l2_meta_format mfmt = {
		.dataformat = V4L2_META_FMT_RKISP2_PARAMS,
		.buffersize = v4l2_isp_buffer_size(RKISP2_PARAMS_MAX_SIZE),
	};

	f->fmt.meta = mfmt;

	return 0;
}

static int rkisp2_params_querycap(struct file *file,
				  void *priv, struct v4l2_capability *cap)
{
	struct video_device *vdev = video_devdata(file);

	strscpy(cap->driver, RKISP2_DRIVER_NAME, sizeof(cap->driver));
	strscpy(cap->card, vdev->name, sizeof(cap->card));
	strscpy(cap->bus_info, RKISP2_BUS_INFO, sizeof(cap->bus_info));

	return 0;
}

/* ISP params video device IOCTLs */
static const struct v4l2_ioctl_ops rkisp2_params_ioctl = {
	.vidioc_reqbufs = vb2_ioctl_reqbufs,
	.vidioc_querybuf = vb2_ioctl_querybuf,
	.vidioc_create_bufs = vb2_ioctl_create_bufs,
	.vidioc_qbuf = vb2_ioctl_qbuf,
	.vidioc_dqbuf = vb2_ioctl_dqbuf,
	.vidioc_prepare_buf = vb2_ioctl_prepare_buf,
	.vidioc_expbuf = vb2_ioctl_expbuf,
	.vidioc_streamon = vb2_ioctl_streamon,
	.vidioc_streamoff = vb2_ioctl_streamoff,
	.vidioc_enum_fmt_meta_out = rkisp2_params_enum_fmt_meta_out,
	.vidioc_g_fmt_meta_out = rkisp2_params_g_fmt_meta_out,
	.vidioc_s_fmt_meta_out = rkisp2_params_g_fmt_meta_out,
	.vidioc_try_fmt_meta_out = rkisp2_params_g_fmt_meta_out,
	.vidioc_querycap = rkisp2_params_querycap,
};

static int rkisp2_params_vb2_queue_setup(struct vb2_queue *vq,
					 unsigned int *num_buffers,
					 unsigned int *num_planes,
					 unsigned int sizes[],
					 struct device *alloc_devs[])
{
	/* \todo num_buffers? */

	*num_planes = 1;

	sizes[0] = v4l2_isp_buffer_size(RKISP2_PARAMS_MAX_SIZE);

	return 0;
}

static int rkisp2_params_vb2_buf_init(struct vb2_buffer *vb)
{
	struct vb2_v4l2_buffer *vbuf = to_vb2_v4l2_buffer(vb);
	struct rkisp2_params_buffer *params_buf = to_rkisp2_params_buffer(vbuf);

	params_buf->cfg = kvmalloc(v4l2_isp_buffer_size(RKISP2_PARAMS_MAX_SIZE),
				   GFP_KERNEL);
	if (!params_buf->cfg)
		return -ENOMEM;

	return 0;
}

static void rkisp2_params_vb2_buf_cleanup(struct vb2_buffer *vb)
{
	struct vb2_v4l2_buffer *vbuf = to_vb2_v4l2_buffer(vb);
	struct rkisp2_params_buffer *params_buf = to_rkisp2_params_buffer(vbuf);

	kvfree(params_buf->cfg);
	params_buf->cfg = NULL;
}

static void rkisp2_params_vb2_buf_queue(struct vb2_buffer *vb)
{
	struct vb2_v4l2_buffer *vbuf = to_vb2_v4l2_buffer(vb);
	struct rkisp2_params_buffer *params_buf = to_rkisp2_params_buffer(vbuf);
	struct vb2_queue *vq = vb->vb2_queue;
	struct rkisp2_params *params = vq->drv_priv;

	spin_lock_irq(&params->buf_lock);
	list_add_tail(&params_buf->queue, &params->params);
	spin_unlock_irq(&params->buf_lock);
}

/*
 * The mesh blocks of a validated buffer: see rkisp2_params_mesh_check(). The
 * sink size is the ISP's active sink format, the one stream start programs.
 */
static int rkisp2_params_check_meshes(struct rkisp2_params *params,
				      const struct v4l2_isp_params_buffer *cfg)
{
	struct v4l2_subdev_format fmt = {
		.which = V4L2_SUBDEV_FORMAT_ACTIVE,
		.pad = RKISP2_ISP_PAD_SINK_VIDEO_DMA_0,
	};
	bool have_fmt = false;
	size_t offset = 0;
	int ret;

	/* The validator checked that the blocks tile data_size exactly. */
	while (offset < cfg->data_size) {
		const struct v4l2_isp_params_block_header *hdr =
			(const void *)&cfg->data[offset];

		offset += hdr->size;
		if ((hdr->type != RKISP2_PARAMS_BLOCK_CAC &&
		     hdr->type != RKISP2_PARAMS_BLOCK_LDCH) ||
		    !(hdr->flags & V4L2_ISP_PARAMS_FL_BLOCK_ENABLE))
			continue;

		if (!have_fmt) {
			ret = v4l2_subdev_call_state_active(&params->rkisp2->isp.sd,
							    pad, get_fmt, &fmt);
			if (ret)
				return ret;
			have_fmt = true;
		}

		ret = rkisp2_params_mesh_check(params, hdr, fmt.format.width,
					       fmt.format.height);
		if (ret)
			return ret;
	}

	return 0;
}

static int rkisp2_params_vb2_buf_prepare(struct vb2_buffer *vb)
{
	struct rkisp2_params *params = vb->vb2_queue->drv_priv;
	struct vb2_v4l2_buffer *vbuf = to_vb2_v4l2_buffer(vb);
	struct rkisp2_params_buffer *params_buf = to_rkisp2_params_buffer(vbuf);
	struct v4l2_isp_params_buffer *cfg = vb2_plane_vaddr(&vbuf->vb2_buf, 0);
	size_t payload_size = vb2_get_plane_payload(vb, 0);
	int ret;

	ret = v4l2_isp_params_validate_buffer_size(params->rkisp2->dev, vb,
						   v4l2_isp_buffer_size(RKISP2_PARAMS_MAX_SIZE));
	if (ret)
		return ret;

	/*
	 * Copy the parameters buffer to the internal scratch buffer to avoid
	 * userspace modifying the buffer content while the driver processes it,
	 * and validate the copy: it is what rkisp2_params_configure() applies,
	 * and the mesh lengths checked here bound the copies the mesh handlers
	 * make in the interrupt handler.
	 */
	memcpy(params_buf->cfg, cfg, payload_size);

	ret = v4l2_isp_params_validate_buffer(params->rkisp2->dev, vb,
					      params_buf->cfg,
					      rkisp2_params_block_types_info,
					      ARRAY_SIZE(rkisp2_params_block_types_info));
	if (ret)
		return ret;

	ret = rkisp2_params_check_meshes(params, params_buf->cfg);
	if (ret)
		return ret;

	/*
	 * An enabled BAY3D block in a running Bayer stream arms 3DNR here, in
	 * process context, before the buffer can reach the interrupt path; a
	 * failure rejects this QBUF and leaves 3DNR unarmed.
	 */
	if (rkisp2_params_has_bay3d(params_buf->cfg)) {
		ret = rkisp2_params_bay3d_request(params);
		if (ret)
			return ret;
	}

	return 0;
}

static void rkisp2_params_vb2_stop_streaming(struct vb2_queue *vq)
{
	struct rkisp2_params *params = vq->drv_priv;
	struct rkisp2_params_buffer *buf;
	LIST_HEAD(tmp_list);

	/*
	 * we first move the buffers into a local list 'tmp_list'
	 * and then we can iterate it and call vb2_buffer_done
	 * without holding the lock
	 */
	spin_lock_irq(&params->buf_lock);
	list_splice_init(&params->params, &tmp_list);
	spin_unlock_irq(&params->buf_lock);

	list_for_each_entry(buf, &tmp_list, queue)
		vb2_buffer_done(&buf->vb.vb2_buf, VB2_BUF_STATE_ERROR);
}

static const struct vb2_ops rkisp2_params_vb2_ops = {
	.queue_setup = rkisp2_params_vb2_queue_setup,
	.buf_init = rkisp2_params_vb2_buf_init,
	.buf_cleanup = rkisp2_params_vb2_buf_cleanup,
	.buf_queue = rkisp2_params_vb2_buf_queue,
	.buf_prepare = rkisp2_params_vb2_buf_prepare,
	.stop_streaming = rkisp2_params_vb2_stop_streaming,
};

static const struct v4l2_file_operations rkisp2_params_fops = {
	.mmap = vb2_fop_mmap,
	.unlocked_ioctl = video_ioctl2,
	.poll = vb2_fop_poll,
	.open = v4l2_fh_open,
	.release = vb2_fop_release
};

static int rkisp2_params_link_validate(struct media_link *link)
{
	/* \todo implement this */
	return 0;
}

static const struct media_entity_operations rkisp2_params_media_ops = {
	.link_validate = rkisp2_params_link_validate,
};

static int rkisp2_params_init_vb2_queue(struct vb2_queue *q,
					struct rkisp2_params *params)
{
	struct rkisp2_vdev_node *node;

	node = container_of(q, struct rkisp2_vdev_node, buf_queue);

	q->type = V4L2_BUF_TYPE_META_OUTPUT;
	q->io_modes = VB2_MMAP | VB2_DMABUF;
	q->drv_priv = params;
	q->ops = &rkisp2_params_vb2_ops;
	q->mem_ops = &vb2_vmalloc_memops;
	q->buf_struct_size = sizeof(struct rkisp2_params_buffer);
	q->timestamp_flags = V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC;
	q->lock = &node->vlock;

	return vb2_queue_init(q);
}

/*
 * The two DMA buffers per core of one mesh, at the uAPI cap. Device-managed,
 * like the 3D LUT buffers: they exist from registration until the device is
 * released, after its video nodes are unregistered and streaming has
 * stopped, so the hardware is never left pointing at a freed mesh, also
 * across stream restarts with the module still enabled. On failure the
 * buffers already allocated are freed and the mesh blocks are rejected at
 * QBUF; nothing else depends on them.
 */
static void rkisp2_params_mesh_alloc(struct rkisp2_params *params,
				     struct rkisp2_params_mesh *mesh,
				     u32 words, const char *name)
{
	struct rkisp2_device *rkisp2 = params->rkisp2;
	unsigned int core, n;

	/* The unwind below frees every slot: start from empty ones. */
	memset(mesh->buf, 0, sizeof(mesh->buf));
	mesh->size = PAGE_ALIGN(words * sizeof(u32));
	mesh->cur = 0;
	mesh->seq = 0;
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		for (n = 0; n < 2; n++) {
			struct rkisp2_dummy_buffer *buf = &mesh->buf[core][n];

			buf->vaddr = dmam_alloc_coherent(rkisp2->dev, mesh->size,
							 &buf->dma_addr,
							 GFP_KERNEL);
			if (!buf->vaddr)
				goto err;
			buf->size = mesh->size;
		}
	}
	return;

err:
	dev_warn(rkisp2->dev, "no %s mesh buffers, %s blocks are rejected\n",
		 name, name);
	for (core = 0; core < ARRAY_SIZE(mesh->buf); core++) {
		for (n = 0; n < 2; n++) {
			struct rkisp2_dummy_buffer *buf = &mesh->buf[core][n];

			if (buf->vaddr)
				dmam_free_coherent(rkisp2->dev, mesh->size,
						   buf->vaddr, buf->dma_addr);
			buf->vaddr = NULL;
		}
	}
}

int rkisp2_params_register(struct rkisp2_device *rkisp2)
{
	struct rkisp2_params *params = &rkisp2->params;
	struct rkisp2_vdev_node *node = &params->vnode;
	struct video_device *vdev = &node->vdev;
	unsigned int i;
	int ret;

	params->rkisp2 = rkisp2;
	params->quantization = V4L2_QUANTIZATION_FULL_RANGE;

	/*
	 * 3D LUT tables, filled from the 3DLUT block in the params ISR path,
	 * so they are allocated here rather than when the block arrives.
	 * Device-managed: they live as long as the ISP device. Without them
	 * the 3DLUT block is ignored; nothing else depends on them.
	 */
	for (i = 0; i < RKISP2_PARAMS_LUT3D_BUFS; i++) {
		params->lut3d[i].vaddr =
			dmam_alloc_coherent(rkisp2->dev, RKISP2_PARAMS_LUT3D_SIZE,
					    &params->lut3d[i].dma, GFP_KERNEL);
		if (!params->lut3d[i].vaddr)
			dev_warn(rkisp2->dev, "no 3D LUT buffer %u\n", i);
	}
	params->lut3d_idx = 0;

	rkisp2_params_mesh_alloc(params, &params->cac, RKISP2_CAC_MESH_MAX, "CAC");
	rkisp2_params_mesh_alloc(params, &params->ldch, RKISP2_LDCH_MESH_MAX,
				 "LDCH");

	mutex_init(&node->vlock);
	INIT_LIST_HEAD(&params->params);
	spin_lock_init(&params->buf_lock);
	mutex_init(&params->bay3d.lock);

	strscpy(vdev->name, RKISP2_PARAMS_DEV_NAME, sizeof(vdev->name));

	video_set_drvdata(vdev, params);
	vdev->ioctl_ops = &rkisp2_params_ioctl;
	vdev->fops = &rkisp2_params_fops;
	vdev->release = video_device_release_empty;
	/*
	 * Provide a mutex to v4l2 core. It will be used
	 * to protect all fops and v4l2 ioctls.
	 */
	vdev->lock = &node->vlock;
	vdev->v4l2_dev = &rkisp2->v4l2_dev;
	vdev->queue = &node->buf_queue;
	vdev->device_caps = V4L2_CAP_STREAMING | V4L2_CAP_META_OUTPUT;
	vdev->entity.ops = &rkisp2_params_media_ops;
	vdev->vfl_dir = VFL_DIR_TX;
	ret = rkisp2_params_init_vb2_queue(vdev->queue, params);
	if (ret)
		goto err_media;

	video_set_drvdata(vdev, params);

	node->pad.flags = MEDIA_PAD_FL_SOURCE;
	ret = media_entity_pads_init(&vdev->entity, 1, &node->pad);
	if (ret)
		goto err_media;

	ret = video_register_device(vdev, VFL_TYPE_VIDEO, -1);
	if (ret) {
		dev_err(rkisp2->dev,
			"failed to register %s, ret=%d\n", vdev->name, ret);
		return ret;
	}

	return 0;

err_media:
	media_entity_cleanup(&vdev->entity);
	mutex_destroy(&node->vlock);
	return ret;
}

void rkisp2_params_unregister(struct rkisp2_device *rkisp2)
{
	struct rkisp2_params *params = &rkisp2->params;
	struct rkisp2_vdev_node *node = &params->vnode;
	struct video_device *vdev = &node->vdev;

	if (!video_is_registered(vdev))
		return;

	vb2_video_unregister_device(vdev);
	media_entity_cleanup(&vdev->entity);
	mutex_destroy(&node->vlock);
}
