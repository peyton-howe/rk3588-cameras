// SPDX-License-Identifier: (GPL-2.0-or-later OR MIT)
/*
 * Rockchip ISP2 Driver - ISP Subdevice
 *
 * Copyright (C) 2019 Collabora, Ltd.
 * Copyright (C) 2026 Ideas on Board Oy.
 *
 * Based on Rockchip ISP1 driver by Rockchip Electronics Co., Ltd.
 * Copyright (C) 2017 Rockchip Electronics Co., Ltd.
 */

#include <linux/iopoll.h>
#include <linux/ktime.h>
#include <linux/pm_runtime.h>
#include <linux/ratelimit.h>
#include <linux/regmap.h>
#include <linux/videodev2.h>
#include <linux/vmalloc.h>

#include <media/v4l2-event.h>

#include "rkisp2-common.h"

#define RKISP2_DEF_SINK_PAD_FMT MEDIA_BUS_FMT_SRGGB10_1X10
#define RKISP2_DEF_SRC_PAD_FMT MEDIA_BUS_FMT_YUYV8_2X8

#define RKISP2_ISP_DEV_NAME	RKISP2_DRIVER_NAME "_isp"

/* ISP3X_DEBAYER_OFFSET: hf_offset[31:16]=1, gain_offset[11:8]=4, offset[4:0]=1 */
#define RKISP2_DEBAYER_OFFSET_DEFAULT	0x00010401

static u16 rkisp2_isp_get_active_sink_pad(struct rkisp2_isp *isp)
{
	struct media_entity *entity = &isp->sd.entity;
	struct media_link *link;

	list_for_each_entry(link, &entity->links, list) {
		if (link->sink->entity != entity ||
		    (link->sink->index != RKISP2_ISP_PAD_SINK_VIDEO_DMA_0 &&
		     link->sink->index != RKISP2_ISP_PAD_SINK_VIDEO_DMA_1 &&
		     link->sink->index != RKISP2_ISP_PAD_SINK_VIDEO_DMA_2))
			continue;

		if (link->flags & MEDIA_LNK_FL_ENABLED) {
			dev_dbg(isp->rkisp2->dev, "%s: active link is %d\n",
				__func__, link->sink->index);
			return link->sink->index;
		}
	}

	/* Default to 0th DMA if no link is active */
	return RKISP2_ISP_PAD_SINK_VIDEO_DMA_0;
}

/* ----------------------------------------------------------------------------
 * Camera Interface registers configurations
 */

/* Image stabilization */
static void rkisp2_config_ism(struct rkisp2_isp *isp,
		const struct v4l2_subdev_state *sd_state)
{
	const struct v4l2_mbus_framefmt *sink_frm =
		v4l2_subdev_state_get_format(sd_state,
					     rkisp2_isp_get_active_sink_pad(isp));
	struct rkisp2_device *rkisp2 = isp->rkisp2;
	u32 val;

	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IS_RECENTER, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IS_MAX_DX, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IS_MAX_DY, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IS_DISPLACE, 0);

	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IS_H_OFFS, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IS_V_OFFS, 0);
	rkisp2_write_split(rkisp2, RKISP2_CIF_ISP_IS_H_SIZE,
			   rkisp2_core_width(rkisp2, 0, sink_frm->width),
			   rkisp2_core_width(rkisp2, 1, sink_frm->width));
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IS_V_SIZE, sink_frm->height);

	/*
	 * IS (Image Stabilization) is always on, working as output crop
	 * - On rk3588 there is no image stabilizer, but the crop portion of it
	 *   exists and must be configured for the pipeline to function
	 */
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IS_CTRL, 1);
	val = rkisp2_read(rkisp2, RKISP2_CIF_ISP_CTRL);
	val |= RKISP2_CIF_ISP_CTRL_ISP_CFG_UPD;
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_CTRL, val);
}

/*
 * configure ISP blocks with input format, size......
 */
static int rkisp2_config_isp(struct rkisp2_isp *isp,
			     const struct v4l2_subdev_state *sd_state)
{
	struct rkisp2_device *rkisp2 = isp->rkisp2;
	u32 isp_ctrl = 0, irq_mask = 0, acq_mult = 0, acq_prop = 0;
	const struct rkisp2_mbus_info *sink_fmt;
	const struct rkisp2_mbus_info *mp_src_fmt;
	const struct v4l2_mbus_framefmt *mp_src_frm;
	const struct v4l2_mbus_framefmt *sp_src_frm;
	const struct v4l2_mbus_framefmt *sink_frm;
	int ret;

	/* All the video sink formats and crops are kept equal */
	sink_frm = v4l2_subdev_state_get_format(sd_state,
						RKISP2_ISP_PAD_SINK_VIDEO_DMA_0);
	/*
	 * This is only used to check if we are doing raw -> raw or raw -> yuv
	 * or yuv -> yuv so we only need to check the main path source pad
	 * format
	 */
	mp_src_frm = v4l2_subdev_state_get_format(sd_state,
					       RKISP2_ISP_PAD_SOURCE_VIDEO_MAIN);

	sink_fmt = rkisp2_mbus_info_get_by_code(sink_frm->code);
	mp_src_fmt = rkisp2_mbus_info_get_by_code(mp_src_frm->code);

	if (sink_fmt->pixel_enc == V4L2_PIXEL_ENC_BAYER) {
		acq_mult = 1;
		if (mp_src_fmt->pixel_enc == V4L2_PIXEL_ENC_BAYER) {
			isp_ctrl = RKISP2_CIF_ISP_CTRL_ISP_MODE_RAW_PICT;
		} else {
			/*
			 * Write exactly what vendor rkisp_config_isp() writes
			 * (0x111). Bits 27:24 are not software-owned: vendor
			 * never sets them, yet a vendor stream reads them as 0xF.
			 * Writing 1s there read back as 0x7 mid-stream, so leave
			 * them to the hardware.
			 */
			rkisp2_write(rkisp2, ISP_DEBAYER_CONTROL,
				     SW_DEBAYER_EN | SW_DEBAYER_FILTER_G_EN |
				     SW_DEBAYER_FILTER_C_EN);
			/*
			 * hf_offset resets to 0x80. rkaiq programs 1, which
			 * gives OFFSET = 0x00010401 (hf_offset 1, gain_offset 4,
			 * offset 1). A debayer params block applied later in
			 * rkisp2_params_pre_configure() overrides this.
			 */
			rkisp2_write(rkisp2, ISP3X_DEBAYER_OFFSET,
				     RKISP2_DEBAYER_OFFSET_DEFAULT);

			isp_ctrl = RKISP2_CIF_ISP_CTRL_ISP_MODE_BAYER_ITU601;
			/*
			 * The CSM full-range bits select the output clipping
			 * range (Y 0-255 vs 16-235, C 0-255 vs 16-240). Follow
			 * the negotiated source pad quantization like mainline
			 * rkisp1, instead of vendor's unconditional full range.
			 */
			if (mp_src_frm->quantization ==
			    V4L2_QUANTIZATION_FULL_RANGE)
				isp_ctrl |= RKISP2_CIF_ISP_CTRL_ISP_CSM_Y_FULL_ENA |
					    RKISP2_CIF_ISP_CTRL_ISP_CSM_C_FULL_ENA;
		}
	} else if (sink_fmt->pixel_enc == V4L2_PIXEL_ENC_YUV) {
		acq_mult = 2;
		isp_ctrl = RKISP2_CIF_ISP_CTRL_ISP_MODE_ITU601;
		irq_mask |= RKISP2_CIF_ISP_DATA_LOSS;
	}

	rkisp2_write(rkisp2, RKISP2_CIF_ISP_CTRL, isp_ctrl);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_ACQ_PROP,
		     acq_prop | sink_fmt->yuv_seq |
		     RKISP2_CIF_ISP_ACQ_PROP_BAYER_PAT(sink_fmt->bayer_pat) |
		     RKISP2_CIF_ISP_ACQ_PROP_FIELD_SEL_ALL);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_ACQ_NR_FRAMES, 0);

	/* Acquisition Size */
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_ACQ_H_OFFS, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_ACQ_V_OFFS, 0);
	rkisp2_write_split(rkisp2, RKISP2_CIF_ISP_ACQ_H_SIZE,
			   acq_mult * rkisp2_core_width(rkisp2, 0, sink_frm->width),
			   acq_mult * rkisp2_core_width(rkisp2, 1, sink_frm->width));
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_ACQ_V_SIZE, sink_frm->height);

	/* ISP Out Area */
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_OUT_H_OFFS, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_OUT_V_OFFS, 0);
	rkisp2_write_split(rkisp2, RKISP2_CIF_ISP_OUT_H_SIZE,
			   rkisp2_core_width(rkisp2, 0, sink_frm->width),
			   rkisp2_core_width(rkisp2, 1, sink_frm->width));
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_OUT_V_SIZE, sink_frm->height);

	irq_mask |= RKISP2_CIF_ISP_FRAME | RKISP2_CIF_ISP_V_START |
		    RKISP2_CIF_ISP_PIC_SIZE_ERROR;
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IMSC, irq_mask);

	sp_src_frm = v4l2_subdev_state_get_format(sd_state,
					       RKISP2_ISP_PAD_SOURCE_VIDEO_SELF);

	/*
	 * Bayer 3DNR: arm now if a queued params buffer enables BAY3D, else
	 * buf_prepare arms it at the first enabled block. The ISP has not
	 * started: no frame interrupt can apply params yet.
	 */
	ret = rkisp2_params_bay3d_start(&rkisp2->params, sink_frm,
					sink_fmt->pixel_enc == V4L2_PIXEL_ENC_BAYER);
	if (ret)
		return ret;

	rkisp2_params_pre_configure(&rkisp2->params, sink_fmt->bayer_pat,
				    sink_frm, mp_src_frm, sp_src_frm);

	isp->sink_fmt = sink_fmt;

	return 0;
}

/* Configure MUX */
static void rkisp2_config_path(struct rkisp2_isp *isp)
{
	struct rkisp2_device *rkisp2 = isp->rkisp2;
	u32 dpcl = rkisp2_read(rkisp2, RKISP2_CIF_VI_DPCL);

	dpcl |= RKISP2_CIF_VI_DPCL_IF_SEL_MIPI;
	rkisp2_write(rkisp2, RKISP2_CIF_VI_DPCL, dpcl);
}

/* Hardware configure Entry */
static int rkisp2_config_cif(struct rkisp2_isp *isp,
			     struct v4l2_subdev_state *sd_state)
{
	int ret;

	ret = rkisp2_config_isp(isp, sd_state);
	if (ret)
		return ret;

	rkisp2_config_ism(isp, sd_state);
	rkisp2_config_path(isp);

	return 0;
}

/*
 * Record the state of a stream that may be wedged, before anything clears
 * it: frame counters, ISP, 3A and MI interrupt status, BAY3D, and the raw
 * read (rawrd) and stats queues. KERN_ERR for a storm (it passes a quiet
 * console and reaches the serial log), KERN_INFO at stream stop. Left core
 * only in dual-ISP mode.
 */
static void rkisp2_isp_dump_state(struct rkisp2_device *rkisp2, bool storm,
				  const char *why)
{
	static DEFINE_RATELIMIT_STATE(storm_rs, DEFAULT_RATELIMIT_INTERVAL,
				      DEFAULT_RATELIMIT_BURST);
	const char *level = storm ? KERN_ERR : KERN_INFO;
	size_t queued[RKISP2_RAWRD_MAX] = { }, free_stats;
	bool streaming[RKISP2_RAWRD_MAX] = { };
	bool curr[RKISP2_RAWRD_MAX] = { };
	unsigned long flags;
	unsigned int i;

	if (storm && !__ratelimit(&storm_rs))
		return;

	for (i = 0; i < rkisp2->dmarx.num_chans && i < RKISP2_RAWRD_MAX; i++) {
		struct rkisp2_dmarx_chan *chan = &rkisp2->dmarx.chan[i];

		spin_lock_irqsave(&chan->buf_lock, flags);
		queued[i] = list_count_nodes(&chan->buf_queue);
		curr[i] = chan->curr_buf;
		streaming[i] = chan->streaming;
		spin_unlock_irqrestore(&chan->buf_lock, flags);
	}
	spin_lock_irqsave(&rkisp2->stats.lock, flags);
	free_stats = list_count_nodes(&rkisp2->stats.stat);
	spin_unlock_irqrestore(&rkisp2->stats.lock, flags);

	dev_printk(level, rkisp2->dev,
		   "%s: complete_frames %lu frame_sequence %u, ISP RIS 0x%08x MIS 0x%08x IMSC 0x%08x ERR 0x%08x CTRL 0x%08x CTRL1 0x%08x FLAGS_SHD 0x%08x, 3A RIS 0x%08x MIS 0x%08x IMSC 0x%08x\n",
		   why, rkisp2->debug.complete_frames,
		   rkisp2->isp.frame_sequence,
		   rkisp2_read(rkisp2, RKISP2_CIF_ISP_RIS),
		   rkisp2_read(rkisp2, RKISP2_CIF_ISP_MIS),
		   rkisp2_read(rkisp2, RKISP2_CIF_ISP_IMSC),
		   rkisp2_read(rkisp2, RKISP2_CIF_ISP_ERR),
		   rkisp2_read(rkisp2, RKISP2_CIF_ISP_CTRL),
		   rkisp2_read(rkisp2, ISP3X_ISP_CTRL1),
		   rkisp2_read(rkisp2, RKISP2_CIF_ISP_FLAGS_SHD),
		   rkisp2_read(rkisp2, ISP_ISP3A_RIS),
		   rkisp2_read(rkisp2, ISP_ISP3A_MIS),
		   rkisp2_read(rkisp2, ISP_ISP3A_IMSC));
	dev_printk(level, rkisp2->dev,
		   "%s: MI RIS 0x%08x MIS 0x%08x IMSC 0x%08x STATUS 0x%08x WR_CTRL2 0x%08x RD_CTRL2 0x%08x, BAY3D CTRL 0x%08x MI_ST 0x%08x RO_CNT 0x%08x state %d, rawrd0-2 streaming/curr/queued %d/%d/%zu %d/%d/%zu %d/%d/%zu, free stats buffers %zu, readback busy %d V_START %d ends 0x%08x of 0x%08x frameloss %lu watchdog %lu stalled %d\n",
		   why,
		   rkisp2_read(rkisp2, RKISP2_CIF_MI_RIS),
		   rkisp2_read(rkisp2, RKISP2_CIF_MI_MIS),
		   rkisp2_read(rkisp2, RKISP2_CIF_MI_IMSC),
		   rkisp2_read(rkisp2, RKISP2_CIF_MI_STATUS),
		   rkisp2_read(rkisp2, ISP3X_MI_WR_CTRL2),
		   rkisp2_read(rkisp2, ISP3X_MI_RD_CTRL2),
		   rkisp2_read(rkisp2, ISP3X_BAY3D_CTRL),
		   rkisp2_read(rkisp2, ISP3X_BAY3D_MI_ST),
		   rkisp2_read(rkisp2, ISP3X_BAY3D_RO_CNT),
		   READ_ONCE(rkisp2->params.bay3d.state),
		   streaming[0], curr[0], queued[0],
		   streaming[1], curr[1], queued[1],
		   streaming[2], curr[2], queued[2], free_stats,
		   READ_ONCE(rkisp2->dmarx.busy), READ_ONCE(rkisp2->dmarx.vstart),
		   READ_ONCE(rkisp2->dmarx.ends),
		   READ_ONCE(rkisp2->dmarx.ends_mask),
		   rkisp2->debug.rawrd_frameloss, rkisp2->debug.rawrd_watchdog,
		   READ_ONCE(rkisp2->dmarx.stalled));
}

static void rkisp2_isp_stop(struct rkisp2_isp *isp)
{
	struct rkisp2_device *rkisp2 = isp->rkisp2;
	u32 val;

	/*
	 * ISP(mi) stop in mi frame end -> Stop ISP(mipi) ->
	 * Stop ISP(isp) ->wait for ISP isp off
	 */

	/* Mask MIPI, MI, ISP, and STATS3A interrupts */
	rkisp2_write(rkisp2, RKISP2_CIF_MIPI_IMSC, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IMSC, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_MI_IMSC, 0);
	rkisp2_write(rkisp2, ISP_ISP3A_IMSC, 0);

	/* Flush posted writes */
	rkisp2_read(rkisp2, RKISP2_CIF_MIPI_IMSC);
	rkisp2_read(rkisp2, RKISP2_CIF_MI_IMSC);
	rkisp2_read(rkisp2, ISP_ISP3A_IMSC);

	/*
	 * Wait until the IRQ handlers have ended. The IRQ handler may still get
	 * invoked later (shared interrupt lines), but it will return immediately as
	 * the interrupts have now been masked.
	 */
	for (unsigned int il = 0; il < ARRAY_SIZE(rkisp2->irqs); ++il) {
		int irq = rkisp2->irqs[il];

		if (irq < 0)
			continue;
		if (il > 0 && rkisp2->irqs[il - 1] == irq)
			continue;

		synchronize_irq(irq);
	}

	/* Clear MIPI, MI, ISP, and STATS3A interrupt status */
	rkisp2_write(rkisp2, RKISP2_CIF_MIPI_ICR, ~0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_ICR, ~0);
	rkisp2_write(rkisp2, RKISP2_CIF_MI_ICR, ~0);
	rkisp2_write(rkisp2, ISP_ISP3A_ICR, ~0);

	/* stop ISP */
	val = rkisp2_read(rkisp2, RKISP2_CIF_ISP_CTRL);
	val &= ~(RKISP2_CIF_ISP_CTRL_ISP_INFORM_ENABLE |
		 RKISP2_CIF_ISP_CTRL_ISP_ENABLE);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_CTRL, val);

	val = rkisp2_read(rkisp2, RKISP2_CIF_ISP_CTRL);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_CTRL,
		     val | RKISP2_CIF_ISP_CTRL_ISP_CFG_UPD);

	readx_poll_timeout(readl, rkisp2->base_addr + RKISP2_CIF_ISP_RIS,
			   val, val & RKISP2_CIF_ISP_OFF, 20, 100);
	/* No need to reset stats3a, as the ISP soft reset covers it */
	rkisp2_write(rkisp2, RKISP2_CIF_VI_IRCL,
		     RKISP2_CIF_VI_IRCL_MIPI_SW_RST |
		     RKISP2_CIF_VI_IRCL_ISP_SW_RST);
	rkisp2_write(rkisp2, RKISP2_CIF_VI_IRCL, 0x0);
}

static void rkisp2_config_clk(struct rkisp2_isp *isp)
{
	struct rkisp2_device *rkisp2 = isp->rkisp2;

	u32 val = (RKISP2_CIF_ICCL_ISP_CLK | RKISP2_CIF_ICCL_CP_CLK |
		   RKISP2_CIF_ICCL_MRSZ_CLK | RKISP2_CIF_ICCL_SRSZ_CLK |
		   RKISP2_CIF_ICCL_JPEG_CLK | RKISP2_CIF_ICCL_MI_CLK |
		   RKISP2_CIF_ICCL_IE_CLK | RKISP2_CIF_ICCL_MIPI_CLK |
		   RKISP2_CIF_ICCL_DCROP_CLK | ICCL_MPFBC_CLK);

	rkisp2_write(rkisp2, RKISP2_CIF_VI_ICCL, val);

	val = RKISP2_CIF_CLK_CTRL_ISP_3A | RKISP2_CIF_CLK_CTRL_ISP_RAW;
	rkisp2_write(rkisp2, RKISP2_CIF_VI_ISP_CLK_CTRL_V12, val);

	val = RKISP2_CIF_SWS_MIPI_DROP_FRM_DIS	| RKISP2_CIF_SWS_ACK_FRM_PRO_DIS;
	rkisp2_write(rkisp2, ISP3X_SWS_CFG, val);
}

static int rkisp2_isp_start(struct rkisp2_isp *isp,
			    const struct v4l2_subdev_state *sd_state,
			    struct media_pad *source)
{
	struct rkisp2_device *rkisp2 = isp->rkisp2;
	u32 val;

	rkisp2_config_clk(isp);

	/* Activate ISP */
	val = rkisp2_read(rkisp2, RKISP2_CIF_ISP_CTRL);
	val |= RKISP2_CIF_ISP_CTRL_ISP_CFG_UPD |
	       RKISP2_CIF_ISP_CTRL_ISP_ENABLE |
	       RKISP2_CIF_ISP_CTRL_ISP_INFORM_ENABLE | RKISP2_CIF_ISP_CTRL_ISP_CFG_UPD_PERMANENT;
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_CTRL, val);

	rkisp2_params_post_configure(&rkisp2->params);

	return 0;
}

/* ----------------------------------------------------------------------------
 * Subdev pad operations
 */

static inline struct rkisp2_isp *to_rkisp2_isp(struct v4l2_subdev *sd)
{
	return container_of(sd, struct rkisp2_isp, sd);
}

static int rkisp2_isp_enum_mbus_code(struct v4l2_subdev *sd,
				     struct v4l2_subdev_state *sd_state,
				     struct v4l2_subdev_mbus_code_enum *code)
{
	unsigned int i, dir;
	int pos = 0;

	if (code->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_0 ||
	    code->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_1 ||
	    code->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_2) {
		dir = RKISP2_ISP_SD_SINK;
	} else if (code->pad == RKISP2_ISP_PAD_SOURCE_VIDEO_MAIN ||
		   code->pad == RKISP2_ISP_PAD_SOURCE_VIDEO_SELF) {
		dir = RKISP2_ISP_SD_SRC;
	} else {
		if (code->index > 0)
			return -EINVAL;
		code->code = MEDIA_BUS_FMT_METADATA_FIXED;
		return 0;
	}

	for (i = 0; ; i++) {
		const struct rkisp2_mbus_info *fmt =
			rkisp2_mbus_info_get_by_index(i);

		if (!fmt)
			return -EINVAL;

		if (fmt->direction & dir)
			pos++;

		if (code->index == pos - 1) {
			code->code = fmt->mbus_code;
			if (fmt->pixel_enc == V4L2_PIXEL_ENC_YUV &&
			    dir == RKISP2_ISP_SD_SRC)
				code->flags =
					V4L2_SUBDEV_MBUS_CODE_CSC_QUANTIZATION;
			return 0;
		}
	}

	return -EINVAL;
}

static int rkisp2_isp_enum_frame_size(struct v4l2_subdev *sd,
				      struct v4l2_subdev_state *sd_state,
				      struct v4l2_subdev_frame_size_enum *fse)
{
	struct rkisp2_isp *isp = to_rkisp2_isp(sd);
	const struct rkisp2_mbus_info *mbus_info;

	if (fse->index > 0)
		return -EINVAL;

	mbus_info = rkisp2_mbus_info_get_by_code(fse->code);
	if (!mbus_info)
		return -EINVAL;

	if (!(mbus_info->direction & RKISP2_ISP_SD_SINK) &&
	    (fse->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_0 ||
	     fse->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_1 ||
	     fse->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_2))
		return -EINVAL;

	if (!(mbus_info->direction & RKISP2_ISP_SD_SRC) &&
	    (fse->pad == RKISP2_ISP_PAD_SOURCE_VIDEO_MAIN ||
	     fse->pad == RKISP2_ISP_PAD_SOURCE_VIDEO_SELF))
		return -EINVAL;

	fse->min_width = RKISP2_ISP_MIN_WIDTH;
	fse->max_width = isp->rkisp2->info->max_width;
	fse->min_height = RKISP2_ISP_MIN_HEIGHT;
	fse->max_height = isp->rkisp2->info->max_height;

	return 0;
}

static int rkisp2_isp_init_state(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *sd_state)
{
	struct v4l2_mbus_framefmt *sink_fmt, *src_fmt;
	enum rkisp2_isp_pad pad;

	for (pad = RKISP2_ISP_PAD_SINK_VIDEO_DMA_0;
	     pad < RKISP2_ISP_PAD_SINK_VIDEO_DMA_MAX; pad++) {
		sink_fmt = v4l2_subdev_state_get_format(sd_state, pad);
		sink_fmt->width = RKISP2_DEFAULT_WIDTH;
		sink_fmt->height = RKISP2_DEFAULT_HEIGHT;
		sink_fmt->field = V4L2_FIELD_NONE;
		sink_fmt->code = RKISP2_DEF_SINK_PAD_FMT;
		sink_fmt->colorspace = V4L2_COLORSPACE_RAW;
		sink_fmt->xfer_func = V4L2_XFER_FUNC_NONE;
		sink_fmt->ycbcr_enc = V4L2_YCBCR_ENC_601;
		sink_fmt->quantization = V4L2_QUANTIZATION_FULL_RANGE;
	}

	for (pad = RKISP2_ISP_PAD_SOURCE_VIDEO_MAIN;
	     pad <= RKISP2_ISP_PAD_SOURCE_VIDEO_SELF; pad++) {
		src_fmt = v4l2_subdev_state_get_format(sd_state, pad);
		*src_fmt = *sink_fmt;
		src_fmt->code = RKISP2_DEF_SRC_PAD_FMT;
		src_fmt->colorspace = V4L2_COLORSPACE_SRGB;
		src_fmt->xfer_func = V4L2_XFER_FUNC_SRGB;
		src_fmt->ycbcr_enc = V4L2_YCBCR_ENC_601;
		src_fmt->quantization = V4L2_QUANTIZATION_LIM_RANGE;
	}

	return 0;
}

static void rkisp2_isp_set_src_fmt(struct rkisp2_isp *isp,
				   struct v4l2_subdev_state *sd_state,
				   struct v4l2_mbus_framefmt *format,
				   u32 pad)
{
	const struct rkisp2_mbus_info *sink_info;
	const struct rkisp2_mbus_info *src_info;
	struct v4l2_mbus_framefmt *sink_fmt;
	struct v4l2_mbus_framefmt *src_fmt;
	bool set_csc;

	/* All the video sink formats and crops are kept equal */
	sink_fmt = v4l2_subdev_state_get_format(sd_state,
						RKISP2_ISP_PAD_SINK_VIDEO_DMA_0);
	src_fmt = v4l2_subdev_state_get_format(sd_state, pad);

	/*
	 * Media bus code. The ISP can operate in pass-through mode (Bayer in,
	 * Bayer out or YUV in, YUV out) or process Bayer data to YUV, but
	 * can't convert from YUV to Bayer.
	 */
	sink_info = rkisp2_mbus_info_get_by_code(sink_fmt->code);

	src_fmt->code = format->code;
	src_info = rkisp2_mbus_info_get_by_code(src_fmt->code);
	if (!src_info || !(src_info->direction & RKISP2_ISP_SD_SRC)) {
		src_fmt->code = RKISP2_DEF_SRC_PAD_FMT;
		src_info = rkisp2_mbus_info_get_by_code(src_fmt->code);
	}

	if (sink_info->pixel_enc == V4L2_PIXEL_ENC_YUV &&
	    src_info->pixel_enc == V4L2_PIXEL_ENC_BAYER) {
		src_fmt->code = sink_fmt->code;
		src_info = sink_info;
	}

	/*
	 * TODO Set source size = sink size if raw mode and source size > sink
	 * size as there is no resizer in raw mode. source size < sink size is
	 * fine because dual crop works in raw mode, unless we're on hardware
	 * with no dual crop in which case this needs to be adjusted as well.
	 */

	src_fmt->width = clamp_t(u32, format->width,
				 RKISP2_ISP_MIN_WIDTH,
				 isp->rkisp2->info->max_width);
	src_fmt->height = clamp_t(u32, format->height,
				  RKISP2_ISP_MIN_HEIGHT,
				  isp->rkisp2->info->max_height);

	/*
	 * Copy the color space for the sink pad. When converting from Bayer to
	 * YUV, default to a limited quantization range.
	 */
	src_fmt->colorspace = sink_fmt->colorspace;
	src_fmt->xfer_func = sink_fmt->xfer_func;
	src_fmt->ycbcr_enc = sink_fmt->ycbcr_enc;

	if (sink_info->pixel_enc == V4L2_PIXEL_ENC_BAYER &&
	    src_info->pixel_enc == V4L2_PIXEL_ENC_YUV)
		src_fmt->quantization = V4L2_QUANTIZATION_LIM_RANGE;
	else
		src_fmt->quantization = sink_fmt->quantization;

	/*
	 * Allow setting the source color space fields when the SET_CSC flag is
	 * set and the source format is YUV. If the sink format is YUV, don't
	 * set the color primaries, transfer function or YCbCr encoding as the
	 * ISP is bypassed in that case and passes YUV data through without
	 * modifications.
	 *
	 * The color primaries and transfer function are configured through the
	 * cross-talk matrix and tone curve respectively. Settings for those
	 * hardware blocks are conveyed through the ISP parameters buffer, as
	 * they need to combine color space information with other image tuning
	 * characteristics and can't thus be computed by the kernel based on the
	 * color space. The source pad colorspace and xfer_func fields are thus
	 * ignored by the driver, but can be set by userspace to propagate
	 * accurate color space information down the pipeline.
	 */
	set_csc = format->flags & V4L2_MBUS_FRAMEFMT_SET_CSC;

	if (set_csc && src_info->pixel_enc == V4L2_PIXEL_ENC_YUV) {
		if (sink_info->pixel_enc == V4L2_PIXEL_ENC_BAYER) {
			/*
			 * When a colorspace is given, start from its standard
			 * V4L2 defaults for the other fields, then let any
			 * explicitly set field override them. Without this a
			 * colorspace-only request (e.g. libcamera sYCC, sent as
			 * JPEG) keeps the limited-range Bayer-to-YUV default
			 * above. JPEG/sYCC thus becomes full range, while
			 * Rec709 stays limited range.
			 */
			if (format->colorspace != V4L2_COLORSPACE_DEFAULT) {
				src_fmt->colorspace = format->colorspace;
				src_fmt->xfer_func =
					V4L2_MAP_XFER_FUNC_DEFAULT(src_fmt->colorspace);
				src_fmt->ycbcr_enc =
					V4L2_MAP_YCBCR_ENC_DEFAULT(src_fmt->colorspace);
				if (format->ycbcr_enc != V4L2_YCBCR_ENC_DEFAULT)
					src_fmt->ycbcr_enc = format->ycbcr_enc;
				src_fmt->quantization =
					V4L2_MAP_QUANTIZATION_DEFAULT(false,
								      src_fmt->colorspace,
								      src_fmt->ycbcr_enc);
			}
			if (format->xfer_func != V4L2_XFER_FUNC_DEFAULT)
				src_fmt->xfer_func = format->xfer_func;
			if (format->ycbcr_enc != V4L2_YCBCR_ENC_DEFAULT)
				src_fmt->ycbcr_enc = format->ycbcr_enc;
		}

		if (format->quantization != V4L2_QUANTIZATION_DEFAULT)
			src_fmt->quantization = format->quantization;
	}

	*format = *src_fmt;

	/*
	 * Restore the SET_CSC flag if it was set to indicate support for the
	 * CSC setting API.
	 */
	if (set_csc)
		format->flags |= V4L2_MBUS_FRAMEFMT_SET_CSC;
}

static void rkisp2_isp_set_sink_fmt(struct rkisp2_isp *isp,
				    struct v4l2_subdev_state *sd_state,
				    struct v4l2_mbus_framefmt *format)
{
	const struct rkisp2_mbus_info *mbus_info;
	struct v4l2_mbus_framefmt *sink_fmt;
	bool is_yuv;
	enum rkisp2_isp_pad pad;

	sink_fmt = v4l2_subdev_state_get_format(sd_state, RKISP2_ISP_PAD_SINK_VIDEO_DMA_0);
	sink_fmt->code = format->code;
	mbus_info = rkisp2_mbus_info_get_by_code(sink_fmt->code);
	if (!mbus_info || !(mbus_info->direction & RKISP2_ISP_SD_SINK)) {
		sink_fmt->code = RKISP2_DEF_SINK_PAD_FMT;
		mbus_info = rkisp2_mbus_info_get_by_code(sink_fmt->code);
	}

	sink_fmt->width = clamp_t(u32, format->width,
				  RKISP2_ISP_MIN_WIDTH,
				  isp->rkisp2->info->max_width);
	sink_fmt->height = clamp_t(u32, format->height,
				   RKISP2_ISP_MIN_HEIGHT,
				   isp->rkisp2->info->max_height);

	/*
	 * Adjust the color space fields. Accept any color primaries and
	 * transfer function for both YUV and Bayer. For YUV any YCbCr encoding
	 * and quantization range is also accepted. For Bayer formats, the YCbCr
	 * encoding isn't applicable, and the quantization range can only be
	 * full.
	 */
	is_yuv = mbus_info->pixel_enc == V4L2_PIXEL_ENC_YUV;

	sink_fmt->colorspace = format->colorspace ? :
			       (is_yuv ? V4L2_COLORSPACE_SRGB :
				V4L2_COLORSPACE_RAW);
	sink_fmt->xfer_func = format->xfer_func ? :
			      V4L2_MAP_XFER_FUNC_DEFAULT(sink_fmt->colorspace);
	if (is_yuv) {
		sink_fmt->ycbcr_enc = format->ycbcr_enc ? :
			V4L2_MAP_YCBCR_ENC_DEFAULT(sink_fmt->colorspace);
		sink_fmt->quantization = format->quantization ? :
			V4L2_MAP_QUANTIZATION_DEFAULT(false, sink_fmt->colorspace,
						      sink_fmt->ycbcr_enc);
	} else {
		/*
		 * The YCbCr encoding isn't applicable for non-YUV formats, but
		 * V4L2 has no "no encoding" value. Hardcode it to Rec. 601, it
		 * should be ignored by userspace.
		 */
		sink_fmt->ycbcr_enc = V4L2_YCBCR_ENC_601;
		sink_fmt->quantization = V4L2_QUANTIZATION_FULL_RANGE;
	}

	*format = *sink_fmt;

	/* Propagate to the other video sink pads */
	for (pad = RKISP2_ISP_PAD_SINK_VIDEO_DMA_1;
	     pad < RKISP2_ISP_PAD_SINK_VIDEO_DMA_MAX; pad++) {
		sink_fmt = v4l2_subdev_state_get_format(sd_state, pad);
		*sink_fmt = *format;
	}
}

static int rkisp2_isp_set_fmt(struct v4l2_subdev *sd,
			      struct v4l2_subdev_state *sd_state,
			      struct v4l2_subdev_format *fmt)
{
	struct rkisp2_isp *isp = to_rkisp2_isp(sd);

	if (fmt->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_0 ||
	    fmt->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_1 ||
	    fmt->pad == RKISP2_ISP_PAD_SINK_VIDEO_DMA_2)
		rkisp2_isp_set_sink_fmt(isp, sd_state, &fmt->format);
	else if (fmt->pad == RKISP2_ISP_PAD_SOURCE_VIDEO_MAIN ||
		 fmt->pad == RKISP2_ISP_PAD_SOURCE_VIDEO_SELF)
		rkisp2_isp_set_src_fmt(isp, sd_state, &fmt->format, fmt->pad);
	else
		fmt->format = *v4l2_subdev_state_get_format(sd_state,
							    fmt->pad);

	return 0;
}

static int rkisp2_subdev_link_validate(struct media_link *link)
{
	return v4l2_subdev_link_validate(link);
}

static const struct v4l2_subdev_pad_ops rkisp2_isp_pad_ops = {
	.enum_mbus_code = rkisp2_isp_enum_mbus_code,
	.enum_frame_size = rkisp2_isp_enum_frame_size,
	.get_fmt = v4l2_subdev_get_fmt,
	.set_fmt = rkisp2_isp_set_fmt,
	.link_validate = v4l2_subdev_link_validate_default,
};

/* ----------------------------------------------------------------------------
 * Stream operations
 */

static int rkisp2_isp_s_stream(struct v4l2_subdev *sd, int enable)
{
	struct rkisp2_isp *isp = to_rkisp2_isp(sd);
	struct rkisp2_device *rkisp2 = isp->rkisp2;
	struct v4l2_subdev_state *sd_state;
	struct media_pad *source_pad = NULL;
	struct media_pad *sink_pad = NULL;
	int ret;

	if (!enable) {
		/*
		 * Record the stream as it ends, before the sensor stops and
		 * the soft reset in rkisp2_isp_stop() clears the registers: a
		 * stream that wedged without a storm is otherwise lost.
		 */
		rkisp2_isp_dump_state(rkisp2, false, "stream stop");
		if (rkisp2->source)
			v4l2_subdev_call(rkisp2->source, video, s_stream,
					 false);
		rkisp2_isp_stop(isp);
		/* The ISP is stopped and quiet: its 3DNR memory can go. */
		rkisp2_params_bay3d_stop(&rkisp2->params);
		return 0;
	}

	sink_pad = &isp->pads[rkisp2_isp_get_active_sink_pad(isp)];
	source_pad = media_pad_remote_pad_unique(sink_pad);
	if (IS_ERR(source_pad)) {
		dev_dbg(rkisp2->dev, "Failed to get source for ISP: %ld\n",
			PTR_ERR(source_pad));
		return -EPIPE;
	}

	if (is_media_entity_v4l2_subdev(source_pad->entity)) {
		rkisp2->source =
			media_entity_to_v4l2_subdev(source_pad->entity);
		if (!rkisp2->source) {
			/* This should really not happen, so is not worth a message. */
			return -EPIPE;
		}
	} else {
		dev_dbg(rkisp2->dev, "ISP source is not a v4l2 subdev\n");
		rkisp2->source = NULL;
	}

	isp->frame_sequence = -1;
	/* The interrupts are masked until rkisp2_config_cif(). */
	memset(rkisp2->irq_guard, 0, sizeof(rkisp2->irq_guard));

	sd_state = v4l2_subdev_lock_and_get_active_state(sd);

	ret = rkisp2_config_cif(isp, sd_state);
	if (ret)
		goto out_free;

	ret = rkisp2_isp_start(isp, sd_state, source_pad);
	if (ret)
		goto out_stop;

	if (rkisp2->source) {
		ret = v4l2_subdev_call(rkisp2->source, video, s_stream, true);
		if (ret)
			goto out_stop;
	}
	goto out_unlock;

out_stop:
	rkisp2_isp_stop(isp);
out_free:
	/* Nothing is left of a stream that did not start: no 3DNR memory. */
	rkisp2_params_bay3d_stop(&rkisp2->params);
out_unlock:
	v4l2_subdev_unlock_state(sd_state);
	return ret;
}

static int rkisp2_isp_subs_evt(struct v4l2_subdev *sd, struct v4l2_fh *fh,
			       struct v4l2_event_subscription *sub)
{
	if (sub->type == V4L2_EVENT_CTRL)
		return v4l2_ctrl_subdev_subscribe_event(sd, fh, sub);

	if (sub->type != V4L2_EVENT_FRAME_SYNC)
		return -EINVAL;

	/* V4L2_EVENT_FRAME_SYNC doesn't require an id, so zero should be set */
	if (sub->id != 0)
		return -EINVAL;

	return v4l2_event_subscribe(fh, sub, 0, NULL);
}

static const struct media_entity_operations rkisp2_isp_media_ops = {
	.link_validate = rkisp2_subdev_link_validate,
};

static const struct v4l2_subdev_video_ops rkisp2_isp_video_ops = {
	.s_stream = rkisp2_isp_s_stream,
};

//TODO: add .s_power?
static const struct v4l2_subdev_core_ops rkisp2_isp_core_ops = {
	.subscribe_event = rkisp2_isp_subs_evt,
	.unsubscribe_event = v4l2_event_subdev_unsubscribe,
};

static const struct v4l2_subdev_ops rkisp2_isp_ops = {
	.core = &rkisp2_isp_core_ops,
	.video = &rkisp2_isp_video_ops,
	.pad = &rkisp2_isp_pad_ops,
};

static const struct v4l2_subdev_internal_ops rkisp2_isp_internal_ops = {
	.init_state = rkisp2_isp_init_state,
};

/*
 * Read-only capability controls, for userspace to read before streaming
 * (see the uAPI header): the number of ISP cores this device drives, 2 in
 * dual-ISP ("unite") mode, and the Bayer 3DNR memory cap. Both are fixed for
 * the life of the device. They have no ops: nothing can set them.
 */
static int rkisp2_isp_ctrls_init(struct rkisp2_isp *isp)
{
	struct v4l2_ctrl_handler *hdl = &isp->ctrls;
	struct v4l2_ctrl_config cores = {
		.id = RKISP2_CID_ISP_CORES,
		.name = "ISP Cores",
		.type = V4L2_CTRL_TYPE_INTEGER,
		.min = 1,
		.max = 2,
		.step = 1,
		.def = rkisp2_num_cores(isp->rkisp2),
		.flags = V4L2_CTRL_FLAG_READ_ONLY,
	};
	struct v4l2_ctrl_config bay3d = {
		.id = RKISP2_CID_BAY3D_MAX_MIB,
		.name = "Bayer 3DNR Memory Cap (MiB)",
		.type = V4L2_CTRL_TYPE_INTEGER,
		.min = 0,
		.max = S32_MAX,
		.step = 1,
		.def = min_t(unsigned int, rkisp2_params_bay3d_max_mib(),
			     S32_MAX),
		.flags = V4L2_CTRL_FLAG_READ_ONLY,
	};
	int ret;

	v4l2_ctrl_handler_init(hdl, 2);
	v4l2_ctrl_new_custom(hdl, &cores, NULL);
	v4l2_ctrl_new_custom(hdl, &bay3d, NULL);
	ret = hdl->error;
	if (ret) {
		v4l2_ctrl_handler_free(hdl);
		return ret;
	}

	isp->sd.ctrl_handler = hdl;
	return 0;
}

int rkisp2_isp_register(struct rkisp2_device *rkisp2)
{
	struct rkisp2_isp *isp = &rkisp2->isp;
	struct media_pad *pads = isp->pads;
	struct v4l2_subdev *sd = &isp->sd;
	int ret;

	isp->rkisp2 = rkisp2;

	v4l2_subdev_init(sd, &rkisp2_isp_ops);
	sd->internal_ops = &rkisp2_isp_internal_ops;
	sd->flags |= V4L2_SUBDEV_FL_HAS_DEVNODE | V4L2_SUBDEV_FL_HAS_EVENTS;
	sd->entity.ops = &rkisp2_isp_media_ops;
	sd->entity.function = MEDIA_ENT_F_PROC_VIDEO_PIXEL_FORMATTER;
	sd->owner = THIS_MODULE;
	strscpy(sd->name, RKISP2_ISP_DEV_NAME, sizeof(sd->name));

	pads[RKISP2_ISP_PAD_SINK_VIDEO_DMA_0].flags = MEDIA_PAD_FL_SINK;
	pads[RKISP2_ISP_PAD_SINK_VIDEO_DMA_1].flags = MEDIA_PAD_FL_SINK;
	pads[RKISP2_ISP_PAD_SINK_VIDEO_DMA_2].flags = MEDIA_PAD_FL_SINK;
	pads[RKISP2_ISP_PAD_SINK_VIDEO_CIF].flags = MEDIA_PAD_FL_SINK;
	pads[RKISP2_ISP_PAD_SINK_PARAMS].flags = MEDIA_PAD_FL_SINK;
	pads[RKISP2_ISP_PAD_SOURCE_VIDEO_MAIN].flags = MEDIA_PAD_FL_SOURCE;
	pads[RKISP2_ISP_PAD_SOURCE_VIDEO_SELF].flags = MEDIA_PAD_FL_SOURCE;
	pads[RKISP2_ISP_PAD_SOURCE_STATS].flags = MEDIA_PAD_FL_SOURCE;

	ret = media_entity_pads_init(&sd->entity, RKISP2_ISP_PAD_MAX, pads);
	if (ret)
		goto err_entity_cleanup;

	ret = rkisp2_isp_ctrls_init(isp);
	if (ret)
		goto err_entity_cleanup;

	ret = v4l2_subdev_init_finalize(sd);
	if (ret)
		goto err_ctrls_free;

	ret = v4l2_device_register_subdev(&rkisp2->v4l2_dev, sd);
	if (ret) {
		dev_err(rkisp2->dev, "Failed to register isp subdev\n");
		goto err_subdev_cleanup;
	}

	return 0;

err_subdev_cleanup:
	v4l2_subdev_cleanup(sd);
err_ctrls_free:
	sd->ctrl_handler = NULL;
	v4l2_ctrl_handler_free(&isp->ctrls);
err_entity_cleanup:
	media_entity_cleanup(&sd->entity);
	isp->sd.v4l2_dev = NULL;
	return ret;
}

void rkisp2_isp_unregister(struct rkisp2_device *rkisp2)
{
	struct rkisp2_isp *isp = &rkisp2->isp;

	if (!isp->sd.v4l2_dev)
		return;

	v4l2_device_unregister_subdev(&isp->sd);
	v4l2_subdev_cleanup(&isp->sd);
	isp->sd.ctrl_handler = NULL;
	v4l2_ctrl_handler_free(&isp->ctrls);
	media_entity_cleanup(&isp->sd.entity);
}

/* ----------------------------------------------------------------------------
 * Interrupt handlers
 */

static void rkisp2_isp_queue_event_sof(struct rkisp2_isp *isp)
{
	struct v4l2_event event = {
		.type = V4L2_EVENT_FRAME_SYNC,
	};

	event.u.frame_sync.frame_sequence = isp->frame_sequence;
	v4l2_event_queue(isp->sd.devnode, &event);
}

/*
 * Interrupt storm guard. A healthy stream enters each handler a few times
 * per frame (isp_irq: V_START and FRAME; mi_irq: one or two frame ends), at
 * most ~1,500 times a second at the 300 fps ceiling: 15 per 10 ms. The
 * board saw two storms: ~106k/s (1,060 per 10 ms) while the 3A done bits
 * held isp_irq, which a stream survived, and ~1M/s (~10,000 per 10 ms, the
 * rate a ~1 us handler allows on one CPU) after a 3DNR stall, which needed
 * a power cycle. 5,000 entries in 10 ms (500k/s) is 300 times the busiest
 * healthy stream and 4.7 times the 3A hold, and trips within about 5 ms of
 * a storm like the second one; ~10,000 would sit right at its rate and
 * could miss it.
 */
#define RKISP2_IRQ_STORM_WINDOW_NS	(10 * NSEC_PER_MSEC)
#define RKISP2_IRQ_STORM_MAX		5000

/* Count one handler entry at @now; true above the storm rate. */
static bool rkisp2_irq_storm(struct rkisp2_irq_guard *g, u64 now)
{
	if (now - g->window_ns >= RKISP2_IRQ_STORM_WINDOW_NS) {
		g->window_ns = now;
		g->count = 0;
	}
	return ++g->count > RKISP2_IRQ_STORM_MAX;
}

/* Mask and clear every ISP interrupt source, on both cores. */
static void rkisp2_irq_storm_mask(struct rkisp2_device *rkisp2)
{
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_IMSC, 0);
	rkisp2_write(rkisp2, ISP_ISP3A_IMSC, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_MI_IMSC, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_MIPI_IMSC, 0);
	rkisp2_write(rkisp2, RKISP2_CIF_ISP_ICR, ~0);
	rkisp2_write(rkisp2, ISP_ISP3A_ICR, ~0);
	rkisp2_write(rkisp2, RKISP2_CIF_MI_ICR, ~0);
	rkisp2_write(rkisp2, RKISP2_CIF_MIPI_ICR, ~0);
}

/*
 * Called at every entry of an interrupt handler. Above the storm rate,
 * report once with the stall registers, mask every ISP interrupt source
 * so that the CPU survives, and return true: the handler then returns
 * IRQ_NONE until the next stream start. If the line keeps firing anyway
 * (a source this does not mask), the kernel's spurious interrupt detector
 * sees only IRQ_NONE and disables the line ("nobody cared").
 */
bool rkisp2_irq_storm_guard(struct rkisp2_device *rkisp2,
			    enum rkisp2_irq_line line)
{
	struct rkisp2_irq_guard *g = &rkisp2->irq_guard[line];

	if (g->tripped)
		return true;
	if (!rkisp2_irq_storm(g, ktime_get_mono_fast_ns()))
		return false;

	g->tripped = true;
	dev_err_ratelimited(rkisp2->dev,
			    "interrupt storm on %s: over %u entries in 10 ms, masking all ISP interrupts until the stream stops\n",
			    line == RKISP2_IRQ_ISP ? "isp_irq" : "mi_irq",
			    RKISP2_IRQ_STORM_MAX);
	rkisp2_isp_dump_state(rkisp2, true, "storm");
	rkisp2_irq_storm_mask(rkisp2);
	return true;
}

/*
 * The 3A engines' done interrupts share isp_irq with the ISP's own: vendor's
 * isp_irq_hdl() reads ISP_ISP3A_MIS beside ISP_MIS (hw.c:296-301). Like
 * vendor for Bayer output (rkisp.c:1968-1980), this driver unmasks none of
 * them: the stats read ISP_ISP3A_RIS at frame end instead
 * (rkisp2_stats_isr_eof()). A 3A bit found pending here was unmasked by
 * mistake; it would hold the level-triggered line, and re-enter this
 * handler, until something cleared it. Clear it and mask the 3A interrupts
 * again, on both cores. The engines' results are lost for that frame only.
 * Returns true if there was one.
 */
static bool rkisp2_isp_isr_3a(struct rkisp2_device *rkisp2)
{
	u32 mis = readl(rkisp2->base_addr + ISP_ISP3A_MIS);

	if (rkisp2->unite_base)
		mis |= readl(rkisp2->unite_base + ISP_ISP3A_MIS);
	if (!mis)
		return false;

	rkisp2_write(rkisp2, ISP_ISP3A_IMSC, 0);
	rkisp2_write(rkisp2, ISP_ISP3A_ICR, mis);
	rkisp2->debug.stats3a_irq++;
	dev_warn_ratelimited(rkisp2->dev,
			     "unexpected 3A interrupt 0x%08x: cleared and masked\n",
			     mis);
	return true;
}

static irqreturn_t rkisp2_isp_isr_body(int irq, void *ctx)
{
	struct device *dev = ctx;
	struct rkisp2_device *rkisp2 = dev_get_drvdata(dev);
	bool frame_complete = true;
	u32 status, isp_err;
	bool isr_3a;

	if (!rkisp2->irqs_enabled)
		return IRQ_NONE;
	if (rkisp2_irq_storm_guard(rkisp2, RKISP2_IRQ_ISP))
		return IRQ_NONE;

	isr_3a = rkisp2_isp_isr_3a(rkisp2);

	if (rkisp2->unite_base) {
		u32 left = readl(rkisp2->base_addr + RKISP2_CIF_ISP_RIS);

		/*
		 * Work from the right core, which usually finishes last, and
		 * clear the left core's flags. Remember that the left core's
		 * frame has ended: its flag can come before the right core's.
		 */
		if (left) {
			writel(left, rkisp2->base_addr + RKISP2_CIF_ISP_ICR);
			rkisp2->unite_left_isp |= left & RKISP2_CIF_ISP_FRAME;
		}
		status = readl(rkisp2->unite_base + RKISP2_CIF_ISP_MIS);
		if (!status)
			return left || isr_3a ? IRQ_HANDLED : IRQ_NONE;
	} else {
		status = rkisp2_read(rkisp2, RKISP2_CIF_ISP_MIS);
		if (!status)
			return isr_3a ? IRQ_HANDLED : IRQ_NONE;
	}

	/*
	 * Ack immediately after the MIS read, before the optional unite poll
	 * and before params/stats, so a later edge is latched for the next
	 * interrupt rather than cleared unseen. The poll reads the left
	 * core's RIS; acking this status (right/unite) does not affect it.
	 * In unite mode the left core was already acked above if its RIS
	 * was set; the poll path may ack a late left FRAME below.
	 */
	writel(status, rkisp2_irq_base(rkisp2) + RKISP2_CIF_ISP_ICR);

	if (rkisp2->unite_base) {
		u32 left;

		if ((status & RKISP2_CIF_ISP_FRAME) &&
		    !(rkisp2->unite_left_isp & RKISP2_CIF_ISP_FRAME)) {
			/* The left core has to be done too. Unchanged 1 ms poll. */
			if (readl_poll_timeout_atomic(rkisp2->base_addr +
						      RKISP2_CIF_ISP_RIS,
						      left,
						      left & RKISP2_CIF_ISP_FRAME,
						      10, 1000)) {
				dev_err_ratelimited(rkisp2->dev,
						    "left ISP did not finish its frame\n");
				frame_complete = false;
			} else {
				writel(left, rkisp2->base_addr +
				       RKISP2_CIF_ISP_ICR);
			}
		}
		if (status & RKISP2_CIF_ISP_FRAME)
			rkisp2->unite_left_isp &= ~RKISP2_CIF_ISP_FRAME;
	}

	if (status & RKISP2_CIF_ISP_PIC_SIZE_ERROR) {
		/* Clear pic_size_error */
		isp_err = rkisp2_read(rkisp2, RKISP2_CIF_ISP_ERR);
		if (isp_err & RKISP2_CIF_ISP_ERR_INFORM_SIZE)
			rkisp2->debug.inform_size_error++;
		if (isp_err & RKISP2_CIF_ISP_ERR_IS_SIZE)
			rkisp2->debug.img_stabilization_size_error++;
		if (isp_err & RKISP2_CIF_ISP_ERR_OUTFORM_SIZE)
			rkisp2->debug.outform_size_error++;
		rkisp2_write(rkisp2, RKISP2_CIF_ISP_ERR_CLR, isp_err);
	} else if (status & RKISP2_CIF_ISP_DATA_LOSS) {
		/* keep track of data_loss in debugfs */
		rkisp2->debug.data_loss++;
	}

	/*
	 * Finish frame n before a V_START in the same status starts n + 1:
	 * first read frame n's stats, then apply the params queued for n + 1,
	 * in vendor's order (rkisp_isp_isr(): rkisp_stats_isr(), then "update
	 * changed configs"). Applying params rewrites measurement engines
	 * (RAWAF is turned off and on to be reprogrammed) and, outside
	 * readback, forces a shadow update (ISP_CFG_UPD), so stats read after
	 * it are not frame n's, and the engines a params block enables or
	 * disables would be those of frame n + 1.
	 */
	if (status & RKISP2_CIF_ISP_FRAME) {
		rkisp2->debug.complete_frames++;
		/* AE lite has no done bit: only complete stats after both cores. */
		if (frame_complete)
			rkisp2_stats_isr_eof(&rkisp2->stats);
		/*
		 * Readback: the params go in once the MI frame ends are in
		 * too, with no frame in flight, before the next raw read.
		 */
		if (!rkisp2_dmarx_isp_frame_end(rkisp2))
			rkisp2_params_isr(&rkisp2->params, false);
	}

	/* Vertical sync signal, starting generating new frame */
	if (status & RKISP2_CIF_ISP_V_START) {
		rkisp2->isp.frame_sequence++;
		rkisp2_dmarx_isp_vstart(rkisp2);
		rkisp2_isp_queue_event_sof(&rkisp2->isp);
		/* Count only: a WARN stack dump here ran ~37 ms with IRQs off. */
		if (status & RKISP2_CIF_ISP_FRAME) {
			rkisp2->debug.irq_delay++;
			dev_dbg_ratelimited(rkisp2->dev,
					    "frame end and start in one irq (0x%08x)\n",
					    status);
		}
	}

	return IRQ_HANDLED;
}

/* TEMPORARY: time the handled ISP interrupts (isr_time module param). */
irqreturn_t rkisp2_isp_isr(int irq, void *ctx)
{
	u64 t0 = ktime_get_ns();
	irqreturn_t ret = rkisp2_isp_isr_body(irq, ctx);

	if (ret == IRQ_HANDLED)
		rkisp2_isr_time_add(RKISP2_ISR_TIME_ISP, ktime_get_ns() - t0);
	return ret;
}
