// SPDX-License-Identifier: (GPL-2.0-or-later OR MIT)
/*
 * Copyright (C) 2025 Rockchip Electronics Co., Ltd.
 *
 * Rockchip ISP2 Driver - RAWRD support (memory input to ISP)
 */

#include <linux/module.h>
#include <linux/pm_runtime.h>
#include <media/v4l2-fh.h>
#include <media/v4l2-ioctl.h>
#include <media/v4l2-mc.h>
#include <media/videobuf2-core.h>
#include <media/videobuf2-dma-contig.h>

#include "rkisp2-common.h"

#define RKISP2_RAWRD0_NAME	RKISP2_DRIVER_NAME "_rawrd0"
#define RKISP2_RAWRD1_NAME	RKISP2_DRIVER_NAME "_rawrd1"
#define RKISP2_RAWRD2_NAME	RKISP2_DRIVER_NAME "_rawrd2"

static const struct rkisp2_dmarx_fmt rkisp2_rawrd_formats[] = {
	{
		.fourcc = V4L2_PIX_FMT_SRGGB8,
		.bpp = 8,
	},
	{
		.fourcc = V4L2_PIX_FMT_SBGGR8,
		.bpp = 8,
	},
	{
		.fourcc = V4L2_PIX_FMT_SGRBG8,
		.bpp = 8,
	},
	{
		.fourcc = V4L2_PIX_FMT_SGBRG8,
		.bpp = 8,
	},
	{
		.fourcc = V4L2_PIX_FMT_SRGGB10,
		.bpp = 16,
	},
	{
		.fourcc = V4L2_PIX_FMT_SBGGR10,
		.bpp = 16,
	},
	{
		.fourcc = V4L2_PIX_FMT_SGRBG10,
		.bpp = 16,
	},
	{
		.fourcc = V4L2_PIX_FMT_SGBRG10,
		.bpp = 16,
	},
	{
		.fourcc = V4L2_PIX_FMT_SRGGB12,
		.bpp = 12,
	},
	{
		.fourcc = V4L2_PIX_FMT_SBGGR12,
		.bpp = 12,
	},
	{
		.fourcc = V4L2_PIX_FMT_SGRBG12,
		.bpp = 12,
	},
	{
		.fourcc = V4L2_PIX_FMT_SGBRG12,
		.bpp = 12,
	},
	{
		.fourcc = V4L2_PIX_FMT_SRGGB16,
		.bpp = 16,
	},
	{
		.fourcc = V4L2_PIX_FMT_SBGGR16,
		.bpp = 16,
	},
};

static const struct rkisp2_rawrd_cfg rkisp2_rawrd_cfgs[RKISP2_RAWRD_MAX] = {
	[RKISP2_RAWRD0] = {
		.name = RKISP2_RAWRD0_NAME,
		.base_reg = MI_RAW2_RD_BASE,
		.length_reg = MI_RAW2_RD_LENGTH,
		.enable_mask = SW_CSI_RAW2_RD_EN_ORG,
		.channel_sel = 0,
	},
	[RKISP2_RAWRD1] = {
		.name = RKISP2_RAWRD1_NAME,
		.base_reg = MI_RAW0_RD_BASE,
		.length_reg = MI_RAW0_RD_LENGTH,
		.enable_mask = SW_CSI_RAW0_RD_EN_ORG,
		.channel_sel = 1,
	},
	[RKISP2_RAWRD2] = {
		.name = RKISP2_RAWRD2_NAME,
		.base_reg = MI_RAW1_RD_BASE,
		.length_reg = MI_RAW1_RD_LENGTH,
		.enable_mask = SW_CSI_RAW1_RD_EN_ORG,
		.channel_sel = 2,
	},
};

static inline struct rkisp2_vdev_node *
rkisp2_rawrd_to_node(struct rkisp2_dmarx_chan *chan)
{
	return &chan->vnode;
}

static u32 rkisp2_rawrd_mipi_dt(u32 fourcc)
{
	switch (fourcc) {
	case V4L2_PIX_FMT_SRGGB8:
	case V4L2_PIX_FMT_SBGGR8:
	case V4L2_PIX_FMT_SGRBG8:
	case V4L2_PIX_FMT_SGBRG8:
		return RKISP2_CIF_CSI2_DT_RAW8;
	case V4L2_PIX_FMT_SRGGB10:
	case V4L2_PIX_FMT_SBGGR10:
	case V4L2_PIX_FMT_SGRBG10:
	case V4L2_PIX_FMT_SGBRG10:
		return RKISP2_CIF_CSI2_DT_RAW10;
	case V4L2_PIX_FMT_SRGGB12:
	case V4L2_PIX_FMT_SBGGR12:
	case V4L2_PIX_FMT_SGRBG12:
	case V4L2_PIX_FMT_SGBRG12:
		return RKISP2_CIF_CSI2_DT_RAW12;
	case V4L2_PIX_FMT_SRGGB16:
	case V4L2_PIX_FMT_SBGGR16:
		return RKISP2_CIF_CSI2_DT_RAW16;
	default:
		return RKISP2_CIF_CSI2_DT_RAW12;
	}
}

static const struct rkisp2_dmarx_fmt *
rkisp2_rawrd_find_fmt(const struct rkisp2_dmarx_chan *chan, u32 fourcc)
{
	unsigned int i;

	for (i = 0; i < chan->fmt_cnt; i++)
		if (chan->fmts[i].fourcc == fourcc)
			return &chan->fmts[i];

	return NULL;
}

static void rkisp2_rawrd_set_default_pix(struct rkisp2_dmarx_chan *chan)
{
	struct v4l2_pix_format_mplane *pix = &chan->pix;
	const struct rkisp2_dmarx_fmt *fmt = chan->fmts;
	u32 stride;

	memset(pix, 0, sizeof(*pix));
	pix->width = 1920;
	pix->height = 1080;
	pix->field = V4L2_FIELD_NONE;
	pix->num_planes = 1;
	pix->pixelformat = fmt->fourcc;
	pix->colorspace = V4L2_COLORSPACE_RAW;
	stride = DIV_ROUND_UP(pix->width * fmt->bpp, 8);
	pix->plane_fmt[0].bytesperline = stride;
	pix->plane_fmt[0].sizeimage = stride * pix->height;
	chan->fmt = fmt;
}

static void rkisp2_rawrd_update_stride(struct rkisp2_dmarx_chan *chan)
{
	struct v4l2_pix_format_mplane *pix = &chan->pix;
	u32 stride = DIV_ROUND_UP(pix->width * chan->fmt->bpp, 8);

	pix->plane_fmt[0].bytesperline = stride;
	pix->plane_fmt[0].sizeimage = stride * pix->height;
}

static int rkisp2_rawrd_try_fmt(struct rkisp2_dmarx_chan *chan,
				struct v4l2_pix_format_mplane *pix)
{
	const struct rkisp2_dmarx_fmt *fmt;

	fmt = rkisp2_rawrd_find_fmt(chan, pix->pixelformat);
	if (!fmt)
		fmt = chan->fmts;

	pix->pixelformat = fmt->fourcc;
	pix->field = V4L2_FIELD_NONE;
	pix->num_planes = 1;
	pix->colorspace = V4L2_COLORSPACE_RAW;
	pix->ycbcr_enc = V4L2_YCBCR_ENC_DEFAULT;
	pix->quantization = V4L2_QUANTIZATION_FULL_RANGE;
	pix->xfer_func = V4L2_XFER_FUNC_DEFAULT;

	pix->width = clamp_t(u32, pix->width,
				rkisp2_is_unite(chan->rkisp2) ?
				2 * RKISP2_UNITE_EXTEND_PIXEL : RKISP2_ISP_MIN_WIDTH,
				chan->rkisp2->info->max_width);
	pix->height = clamp_t(u32, pix->height,
				RKISP2_ISP_MIN_HEIGHT,
				chan->rkisp2->info->max_height);

	pix->plane_fmt[0].bytesperline = DIV_ROUND_UP(pix->width * fmt->bpp, 8);
	pix->plane_fmt[0].sizeimage = pix->plane_fmt[0].bytesperline * pix->height;

	return 0;
}

static void rkisp2_rawrd_select(struct rkisp2_dmarx_chan *chan)
{
	struct rkisp2_device *rkisp2 = chan->rkisp2;
	u32 val;
	bool use_uncompress;

	val = rkisp2_read(rkisp2, CSI2RX_RAW_RD_CTRL);
	val &= ~(SW_CSI_RAW_RD_CH_SEL(0x7) |
		 RKISP2_CIF_ISP_CSI_RAW_RD_UNCOMPRESS |
		 RKISP2_CIF_ISP_CSI_RAW_RD_LE_ALIGN);

	/* Keep RAW8 compact; unpack/alignment causes line length mismatch. */
	use_uncompress = rkisp2_rawrd_mipi_dt(chan->fmt->fourcc) !=
			 RKISP2_CIF_CSI2_DT_RAW8;

	/*
	 * Two-exposure reads keep the select at 0, the value vendor's driver
	 * never changes (it writes only bit 2 of this register); the channel
	 * select is for a single read from a channel other than MI_RAW2.
	 */
	val |= SW_CSI_RAW_RD_CH_SEL(rkisp2->dmarx.hdr_x2 ? 0 :
				    chan->cfg->channel_sel);
	if (use_uncompress)
		val |= RKISP2_CIF_ISP_CSI_RAW_RD_UNCOMPRESS |
		       RKISP2_CIF_ISP_CSI_RAW_RD_LE_ALIGN;
	rkisp2_write(rkisp2, CSI2RX_RAW_RD_CTRL, val);
}

static void rkisp2_rawrd_config_mi(struct rkisp2_dmarx_chan *chan)
{
	struct rkisp2_device *rkisp2 = chan->rkisp2;
	const struct v4l2_pix_format_mplane *pix = &chan->pix;
	u32 stride = pix->plane_fmt[0].bytesperline;
	u32 dt, val;

	rkisp2_rawrd_select(chan);
	dt = rkisp2_rawrd_mipi_dt(chan->fmt->fourcc);

	val = rkisp2_read(rkisp2, CSI2RX_DATA_IDS_1);
	val &= ~SW_CSI_ID0(0xff);
	val |= SW_CSI_ID0(dt);
	rkisp2_write(rkisp2, CSI2RX_DATA_IDS_1, val);

	rkisp2_write_split(rkisp2, CSI2RX_RAW_RD_PIC_SIZE,
			   (pix->height << 16) |
				rkisp2_core_width(rkisp2, 0, pix->width),
			   (pix->height << 16) |
				rkisp2_core_width(rkisp2, 1, pix->width));

	if (chan->cfg->length_reg)
		rkisp2_write(rkisp2, chan->cfg->length_reg, stride);

	rkisp2_write(rkisp2, MI_RD_CTRL2, BIT(30));
}

static void rkisp2_rawrd_program_buffer(struct rkisp2_dmarx_chan *chan,
					struct rkisp2_buffer *buf)
{
	struct rkisp2_device *rkisp2 = chan->rkisp2;

	rkisp2_rawrd_select(chan);
	rkisp2_write_left(rkisp2, chan->cfg->base_reg, buf->buff_addr[0]);
	if (rkisp2_is_unite(rkisp2)) {
		/*
		 * The right core starts the overlap before the cut between the
		 * cores. Lines keep their full length.
		 */
		u32 offs = (rkisp2_unite_split(chan->pix.width) -
			    RKISP2_UNITE_EXTEND_PIXEL) * chan->fmt->bpp / 8;

		rkisp2_write_right(rkisp2, chan->cfg->base_reg,
				   buf->buff_addr[0] + offs);
	}
}

/*
 * Program @buf on @chan. @trigger: also start the read (MIPI_CTRL is
 * CSI2RX_CTRL0, and a write with OUTPUT_ENA set starts one). A
 * two-exposure read programs both channels first and starts once
 * (rkisp2_rdbk_trigger_x2()).
 */
static void rkisp2_rawrd_update_mi(struct rkisp2_dmarx_chan *chan,
				   struct rkisp2_buffer *buf, bool trigger)
{
	if (!buf)
		return;

	rkisp2_rawrd_program_buffer(chan, buf);
	if (!trigger)
		return;

	rkisp2_write(chan->rkisp2, RKISP2_CIF_MIPI_CTRL,
		     rkisp2_read(chan->rkisp2, RKISP2_CIF_MIPI_CTRL) |
			     RKISP2_CIF_MIPI_CTRL_OUTPUT_ENA);

	dev_dbg(chan->rkisp2->dev, "%s: %s buffer %pad, output enabled\n",
		__func__, chan->cfg->name, &buf->buff_addr[0]);
}

/*
 * Raw buffers that may wait behind the frame the ISP reads. Above this the
 * oldest waiting one is returned unread (VB2_BUF_STATE_ERROR; libcamera
 * queues it back to VICAP) and counted in debugfs rawrd_frameloss, so the
 * ISP always reads the freshest frame and VICAP keeps two of libcamera's
 * four raw buffers. 0: no limit (VICAP then runs out of buffers instead).
 */
static unsigned int rawrd_queue_max = 1;
module_param(rawrd_queue_max, uint, 0644);
MODULE_PARM_DESC(rawrd_queue_max,
		 "Raw buffers that may wait for the ISP; above it the oldest is returned unread and counted in rawrd_frameloss (default 1, 0 = no limit)");

/*
 * Two-exposure readback for the HDR merge (vendor HDR_RDBK_FRAME2,
 * rkisp.c rkisp_trigger_read_back() and rkisp_rdbk_isr()): each read takes
 * the long exposure from rawrd1 (MI_RAW0, vendor rawrd0_m, the BUF_MIDDLE
 * frame of an HDR_X2 VICAP) and the short one from rawrd0 (MI_RAW2, vendor
 * rawrd2_s), with the CSI2RX input mode 5 instead of 4. Off: one exposure,
 * as libcamera uses it. Read when the first rawrd channel starts.
 */
static bool rawrd_hdr_x2;
module_param(rawrd_hdr_x2, bool, 0644);
MODULE_PARM_DESC(rawrd_hdr_x2,
		 "Read two exposures per frame, long from rawrd1 and short from rawrd0, for the HDR merge (default off)");

/* CSI2RX_CTRL0 input modes of a readback (vendor enum hdr_op_mode) */
#define RKISP2_IBUF_RDBK_FRAME1	4
#define RKISP2_IBUF_RDBK_FRAME2	5

/*
 * Readback watchdog: a frame still in flight this long after its read
 * started is given up (rkisp2_rdbk_watchdog()). A read takes one frame of
 * ISP time, ~18 ms at 4608x2592 and under 60 ms even at the lowest ISP
 * clock vendor sets, whatever the sensor frame rate: the watchdog only runs
 * while a read is in flight.
 */
static unsigned int rawrd_timeout_ms = 1000;
module_param(rawrd_timeout_ms, uint, 0644);
MODULE_PARM_DESC(rawrd_timeout_ms,
		 "Readback watchdog: give up a raw frame not ended this many ms after its read started (default 1000, 0 = off)");

/*
 * The frame ends a read waits for: the ISP FRAME, and the MI frame end of
 * each output path that writes the frame (streaming and not stopping).
 * Vendor reads MI_CTRL_SHD for the paths (rkisp_check_mi_ends_mask()); the
 * capture state is used here because rawrd starts before the paths do
 * (rkisp2_dmarx_path_started() covers that window).
 */
static u32 rkisp2_rdbk_ends_mask(struct rkisp2_device *rkisp2)
{
	u32 mask = RKISP2_RDBK_ISP_FRAME;
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(rkisp2->capture_devs); i++) {
		struct rkisp2_capture *cap = &rkisp2->capture_devs[i];

		if (READ_ONCE(cap->is_streaming) && !READ_ONCE(cap->is_stopping))
			mask |= RKISP2_CIF_MI_FRAME(cap);
	}
	return mask;
}

/* Whether any rawrd channel streams (dmarx->lock held). */
static bool rkisp2_rdbk_streaming(struct rkisp2_dmarx *dmarx)
{
	unsigned int i;

	for (i = 0; i < dmarx->num_chans; i++)
		if (dmarx->chan[i].streaming)
			return true;
	return false;
}

/*
 * Two-exposure reads (dmarx->lock held): whether both the long and the short
 * channel stream and have a buffer waiting, so a read never pairs a long
 * exposure with nothing.
 */
static bool rkisp2_rdbk_pair_ready(struct rkisp2_dmarx *dmarx)
{
	static const enum rkisp2_rawrd_id ids[] = {
		RKISP2_RAWRD0, RKISP2_RAWRD1,
	};
	unsigned int i;
	bool ready = true;

	for (i = 0; i < ARRAY_SIZE(ids) && ready; i++) {
		struct rkisp2_dmarx_chan *chan = &dmarx->chan[ids[i]];

		spin_lock(&chan->buf_lock);
		ready = chan->streaming && !chan->curr_buf &&
			!list_empty(&chan->buf_queue);
		spin_unlock(&chan->buf_lock);
	}
	return ready;
}

/*
 * Start a two-exposure read (dmarx->lock held, both bases programmed, the
 * ISP idle), as vendor rkisp_trigger_read_back() does for HDR_RDBK_FRAME2:
 * the merge goes to X2 mode from the input mode, not from the params
 * (rkisp.c:752-776; csi.c:639-662), with a forced shadow update when that
 * changes it (rkisp.c:773-777, :921-924). Then one CSI2RX_CTRL0 write with
 * input mode 5 and the enable starts the read (rkisp.c:955-964). Each extra
 * CTRL0 write with the enable starts another read, so it is written once,
 * after both bases.
 */
static void rkisp2_rdbk_trigger_x2(struct rkisp2_device *rkisp2)
{
	u32 val;

	rkisp2_params_hdrmge_rdbk_x2(&rkisp2->params);

	val = rkisp2_read(rkisp2, CSI2RX_CTRL0);
	val &= ~(SW_IBUF_OP_MODE(0xf) | SW_DMA_2FRM_MODE(0x3));
	val |= SW_IBUF_OP_MODE(RKISP2_IBUF_RDBK_FRAME2) | SW_CSI2RX_EN;
	rkisp2_write(rkisp2, CSI2RX_CTRL0, val);
}

/*
 * Start the next read (dmarx->lock held): only with no frame in flight, on
 * every streaming channel that has a buffer waiting (with hdr_x2: only once
 * both exposures have one). This is the only place a read starts. Returns
 * true if one was started.
 */
static bool rkisp2_rdbk_kick(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	bool kicked = false;
	unsigned int i;

	lockdep_assert_held(&dmarx->lock);
	if (dmarx->busy || dmarx->stalled)
		return false;
	if (dmarx->hdr_x2 && !rkisp2_rdbk_pair_ready(dmarx))
		return false;

	for (i = 0; i < dmarx->num_chans; i++) {
		struct rkisp2_dmarx_chan *chan = &dmarx->chan[i];
		struct rkisp2_buffer *buf;

		spin_lock(&chan->buf_lock);
		if (!chan->streaming || chan->curr_buf ||
		    list_empty(&chan->buf_queue)) {
			spin_unlock(&chan->buf_lock);
			continue;
		}
		buf = list_first_entry(&chan->buf_queue, struct rkisp2_buffer,
				       queue);
		list_del(&buf->queue);
		chan->queued--;
		chan->curr_buf = buf;
		spin_unlock(&chan->buf_lock);

		rkisp2_rawrd_update_mi(chan, buf, !dmarx->hdr_x2);
		kicked = true;
	}
	if (!kicked)
		return false;
	if (dmarx->hdr_x2)
		rkisp2_rdbk_trigger_x2(rkisp2);

	dmarx->busy = true;
	dmarx->vstart = false;
	dmarx->ends = 0;
	dmarx->ends_mask = rkisp2_rdbk_ends_mask(rkisp2);
	dmarx->kick_jiffies = jiffies;
	if (READ_ONCE(rawrd_timeout_ms))
		mod_delayed_work(dmarx->wq, &dmarx->watchdog,
				 msecs_to_jiffies(READ_ONCE(rawrd_timeout_ms)));
	return true;
}

/*
 * Hand back the raw buffers of the frame in flight with @state (dmarx->lock
 * held); unread ones (VB2_BUF_STATE_ERROR) count as frame loss.
 */
static void rkisp2_rdbk_retire(struct rkisp2_device *rkisp2,
			       enum vb2_buffer_state state)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	unsigned int i;

	lockdep_assert_held(&dmarx->lock);
	for (i = 0; i < dmarx->num_chans; i++) {
		struct rkisp2_dmarx_chan *chan = &dmarx->chan[i];
		struct rkisp2_buffer *buf;

		spin_lock(&chan->buf_lock);
		buf = chan->curr_buf;
		chan->curr_buf = NULL;
		spin_unlock(&chan->buf_lock);
		if (!buf)
			continue;
		if (state == VB2_BUF_STATE_ERROR)
			rkisp2->debug.rawrd_frameloss++;
		vb2_buffer_done(&buf->vb.vb2_buf, state);
	}
	dmarx->busy = false;
	/* rkisp2_rawrd_stop_streaming() waits for this */
	wake_up(&dmarx->idle);
}

/*
 * The frame in flight has ended (dmarx->lock held): its raw buffers are
 * read, and the ISP is idle until the next read starts. Apply the next
 * params buffer now and force its shadow update (rkisp2_params_isr()),
 * before that read (vendor rkisp_trigger_read_back()): the stats of the
 * frame were read at its FRAME, before this, and the lock keeps buf_queue
 * from starting a read until the params are in and latched.
 */
static void rkisp2_rdbk_done(struct rkisp2_device *rkisp2)
{
	rkisp2_rdbk_retire(rkisp2, VB2_BUF_STATE_DONE);
	rkisp2->dmarx.wd_retried = false;
	rkisp2_params_isr(&rkisp2->params, true);
	if (rkisp2_rdbk_kick(rkisp2))
		rkisp2->debug.rawrd_kick_isr++;
}

/*
 * Frame ends @ends of the frame in flight were handled (dmarx->lock held):
 * once all are in, complete the frame.
 */
static void rkisp2_rdbk_ended(struct rkisp2_device *rkisp2, u32 ends)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;

	lockdep_assert_held(&dmarx->lock);
	if (!dmarx->busy)
		return;
	dmarx->ends |= ends & dmarx->ends_mask;
	if (dmarx->ends == dmarx->ends_mask)
		rkisp2_rdbk_done(rkisp2);
}

/*
 * Return the oldest waiting buffer of @chan unread if more than @max wait
 * (dmarx->lock held). Returns whether one was returned.
 */
static bool rkisp2_rdbk_drop_oldest(struct rkisp2_device *rkisp2,
				    struct rkisp2_dmarx_chan *chan,
				    unsigned int max)
{
	struct rkisp2_buffer *buf = NULL;

	spin_lock(&chan->buf_lock);
	if (chan->queued > max) {
		buf = list_first_entry(&chan->buf_queue, struct rkisp2_buffer,
				       queue);
		list_del(&buf->queue);
		chan->queued--;
		rkisp2->debug.rawrd_frameloss++;
		vb2_buffer_done(&buf->vb.vb2_buf, VB2_BUF_STATE_ERROR);
	}
	spin_unlock(&chan->buf_lock);
	return buf;
}

static unsigned int rkisp2_rdbk_waiting(struct rkisp2_dmarx_chan *chan)
{
	unsigned int n;

	spin_lock(&chan->buf_lock);
	n = chan->queued;
	spin_unlock(&chan->buf_lock);
	return n;
}

/*
 * Keep at most rawrd_queue_max buffers waiting on @chan (dmarx->lock held):
 * return the oldest unread.
 *
 * Two-exposure reads pair the long and the short buffers in queue order, so
 * they are only dropped as pairs, once both channels are over the limit.
 * Trimming one channel alone (board hdr-rc-board5: a short buffer requeued
 * before its long partner) dropped a short exposure and left every later
 * read pairing a long frame with the next short one (rawrd_frameloss +1 in
 * three of six X2 runs). A channel ahead of its partner waits instead; vb2
 * bounds it by the buffers userspace has.
 */
static void rkisp2_rdbk_trim(struct rkisp2_device *rkisp2,
			     struct rkisp2_dmarx_chan *chan)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	unsigned int max = READ_ONCE(rawrd_queue_max);
	struct rkisp2_dmarx_chan *s, *l;

	if (!max)
		return;
	if (!dmarx->hdr_x2) {
		while (rkisp2_rdbk_drop_oldest(rkisp2, chan, max))
			;
		return;
	}

	s = &dmarx->chan[RKISP2_RAWRD0];
	l = &dmarx->chan[RKISP2_RAWRD1];
	while (rkisp2_rdbk_waiting(s) > max && rkisp2_rdbk_waiting(l) > max) {
		rkisp2_rdbk_drop_oldest(rkisp2, s, max);
		rkisp2_rdbk_drop_oldest(rkisp2, l, max);
	}
}

/* Return every waiting raw buffer unread (dmarx->lock held). */
static void rkisp2_rdbk_flush(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	struct rkisp2_buffer *buf;
	unsigned int i;

	for (i = 0; i < dmarx->num_chans; i++) {
		struct rkisp2_dmarx_chan *chan = &dmarx->chan[i];

		spin_lock(&chan->buf_lock);
		while (!list_empty(&chan->buf_queue)) {
			buf = list_first_entry(&chan->buf_queue,
					       struct rkisp2_buffer, queue);
			list_del(&buf->queue);
			chan->queued--;
			rkisp2->debug.rawrd_frameloss++;
			vb2_buffer_done(&buf->vb.vb2_buf, VB2_BUF_STATE_ERROR);
		}
		spin_unlock(&chan->buf_lock);
	}
}

/* Whether an output path streams: outside stream start and stop. */
static bool rkisp2_rdbk_capturing(struct rkisp2_device *rkisp2)
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(rkisp2->capture_devs); i++)
		if (READ_ONCE(rkisp2->capture_devs[i].is_streaming))
			return true;
	return false;
}

/*
 * Readback watchdog, on the driver's own ordered workqueue: the frame in
 * flight has not ended rawrd_timeout_ms after its read started.
 *
 * - Its ISP FRAME came, an MI frame end did not (a path stopped, a lost
 *   interrupt): the frame was processed; complete it as usual.
 * - Otherwise the ISP did not end it (or never started it). Return its raw
 *   buffer unread and start the next waiting one, never the same buffer
 *   again, without params: the ISP may still be inside the frame, so they
 *   stay queued for the next frame end. That frame's V_START, if it came,
 *   was its only effect on the sequence: libcamera misses one sequence.
 *   If the next frame does not end either, give up: no more reads, and
 *   every raw buffer is returned at once, until the stream restarts or the
 *   ISP ends a frame again.
 *
 * Nothing here touches the ISP's interrupts or shadow update (with CAC or
 * LDCH on, a few registers are read for the stall traces).
 */
static void rkisp2_rdbk_watchdog(struct work_struct *work)
{
	struct rkisp2_dmarx *dmarx = container_of(to_delayed_work(work),
						  struct rkisp2_dmarx, watchdog);
	struct rkisp2_device *rkisp2 = container_of(dmarx, struct rkisp2_device,
						    dmarx);
	unsigned int ms = READ_ONCE(rawrd_timeout_ms);
	unsigned long flags, due;
	u32 ends, mask;
	bool vstart;

	spin_lock_irqsave(&dmarx->lock, flags);
	if (!dmarx->busy || !ms)
		goto out;
	due = dmarx->kick_jiffies + msecs_to_jiffies(ms);
	if (time_before(jiffies, due)) {
		mod_delayed_work(dmarx->wq, &dmarx->watchdog, due - jiffies);
		goto out;
	}
	if (!rkisp2_rdbk_capturing(rkisp2)) {
		/* stream start or stop: no output path to end the frame yet */
		dmarx->kick_jiffies = jiffies;
		mod_delayed_work(dmarx->wq, &dmarx->watchdog,
				 msecs_to_jiffies(ms));
		goto out;
	}

	rkisp2->debug.rawrd_watchdog++;
	ends = dmarx->ends;
	mask = dmarx->ends_mask;
	vstart = dmarx->vstart;
	if (ends & RKISP2_RDBK_ISP_FRAME) {
		dev_warn(rkisp2->dev,
			 "readback: frame ends 0x%08x of 0x%08x %u ms after the read started: frame completed\n",
			 ends, mask, ms);
		rkisp2_rdbk_done(rkisp2);
		goto out;
	}

	/* CAC on: CAC_CTRL and the frame state for regs/ldch cac_trace */
	rkisp2_params_cac_trace_wd(&rkisp2->params);
	/* LDCH on: the stalled frame's LDCH_STS (MAP_ERR) for regs/ldch */
	rkisp2_params_ldch_wd(&rkisp2->params);
	/* two exposures: the read's input setup, streaming (not after stop) */
	if (dmarx->hdr_x2)
		dev_warn(rkisp2->dev,
			 "readback x2: CTRL0 0x%08x RAW_RD_CTRL 0x%08x HDRMGE_CTRL 0x%08x GAIN_CTRL 0x%08x RAW0 0x%08x/0x%08x RAW2 0x%08x/0x%08x\n",
			 rkisp2_read(rkisp2, CSI2RX_CTRL0),
			 rkisp2_read(rkisp2, CSI2RX_RAW_RD_CTRL),
			 rkisp2_read(rkisp2, ISP3X_HDRMGE_CTRL),
			 rkisp2_read(rkisp2, ISP3X_GAIN_CTRL),
			 rkisp2_read(rkisp2, MI_RAW0_RD_BASE),
			 rkisp2_read(rkisp2, MI_RAW0_RD_BASE_SHD),
			 rkisp2_read(rkisp2, MI_RAW2_RD_BASE),
			 rkisp2_read(rkisp2, MI_RAW2_RD_BASE_SHD));
	rkisp2_rdbk_retire(rkisp2, VB2_BUF_STATE_ERROR);
	if (dmarx->wd_retried) {
		dmarx->stalled = true;
		rkisp2_rdbk_flush(rkisp2);
		dev_err(rkisp2->dev,
			"readback: again no frame end %u ms after the read started (V_START %s, ends 0x%08x of 0x%08x): reads stopped, restart the stream\n",
			ms, vstart ? "seen" : "not seen", ends, mask);
		goto out;
	}
	dmarx->wd_retried = true;
	dev_warn(rkisp2->dev,
		 "readback: no frame end %u ms after the read started (V_START %s, ends 0x%08x of 0x%08x): frame dropped, next read started\n",
		 ms, vstart ? "seen" : "not seen", ends, mask);
	rkisp2_rdbk_kick(rkisp2);
out:
	spin_unlock_irqrestore(&dmarx->lock, flags);
}

/* The readback lock and watchdog (rkisp2_dmarx_register()). */
static int rkisp2_rdbk_init(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;

	spin_lock_init(&dmarx->lock);
	init_waitqueue_head(&dmarx->idle);
	INIT_DELAYED_WORK(&dmarx->watchdog, rkisp2_rdbk_watchdog);
	dmarx->wq = alloc_ordered_workqueue("%s-rdbk", WQ_HIGHPRI,
					    dev_name(rkisp2->dev));
	return dmarx->wq ? 0 : -ENOMEM;
}

static void rkisp2_rdbk_cleanup(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;

	if (!dmarx->wq)
		return;
	cancel_delayed_work_sync(&dmarx->watchdog);
	destroy_workqueue(dmarx->wq);
	dmarx->wq = NULL;
}

/*
 * An output path started (rkisp2_cap_stream_enable()). @forced: its MI
 * configuration was force-updated, so it writes the next frame that starts.
 * If the frame in flight has not started yet (rawrd streams on before the
 * capture paths, so the first read can be started before them), it then
 * waits for this path's frame end too.
 */
void rkisp2_dmarx_path_started(struct rkisp2_capture *cap, bool forced)
{
	struct rkisp2_dmarx *dmarx = &cap->rkisp2->dmarx;
	unsigned long flags;

	if (!forced)
		return;
	spin_lock_irqsave(&dmarx->lock, flags);
	if (dmarx->busy && !dmarx->vstart)
		dmarx->ends_mask |= RKISP2_CIF_MI_FRAME(cap);
	spin_unlock_irqrestore(&dmarx->lock, flags);
}

/*
 * Whether the ISP input is (or, with no rawrd channel streaming yet, is
 * about to be) a two-exposure readback. rawrd's vb2 queue needs a buffer
 * before it starts, so its stream start, which latches hdr_x2, usually
 * comes after the ISP start has applied the first params buffer: the
 * module parameter stands in for the latch until then.
 */
bool rkisp2_dmarx_hdr_x2(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	unsigned int i;

	for (i = 0; i < dmarx->num_chans; i++)
		if (READ_ONCE(dmarx->chan[i].streaming))
			return READ_ONCE(dmarx->hdr_x2);
	return READ_ONCE(rawrd_hdr_x2) && dmarx->num_chans > RKISP2_RAWRD1;
}

/*
 * Whether a readback input can end no more frames: no rawrd channel
 * streams, so no read starts, and none is in flight. A stopping output
 * path then waits for a frame end that never comes.
 */
bool rkisp2_dmarx_input_done(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	unsigned long flags;
	bool done;

	if (!dmarx->num_chans)
		return false;
	spin_lock_irqsave(&dmarx->lock, flags);
	done = !dmarx->busy && !rkisp2_rdbk_streaming(dmarx);
	spin_unlock_irqrestore(&dmarx->lock, flags);
	return done;
}

/* ISP V_START handled: the frame in flight has started. */
void rkisp2_dmarx_isp_vstart(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;

	spin_lock(&dmarx->lock);
	if (dmarx->busy)
		dmarx->vstart = true;
	spin_unlock(&dmarx->lock);
}

/*
 * ISP FRAME handled, after the stats were read. Returns true if a readback
 * stream owns the params application of this frame end: it happens when the
 * frame has ended (rkisp2_rdbk_done()), or now if no read is in flight.
 */
bool rkisp2_dmarx_isp_frame_end(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	bool rdbk;

	spin_lock(&dmarx->lock);
	rdbk = rkisp2_rdbk_streaming(dmarx);
	if (dmarx->busy) {
		rkisp2_rdbk_ended(rkisp2, RKISP2_RDBK_ISP_FRAME);
	} else if (rdbk) {
		if (dmarx->stalled) {
			/* a frame the watchdog gave up has ended after all */
			dmarx->stalled = false;
			dmarx->wd_retried = false;
			dev_info_ratelimited(rkisp2->dev,
					     "readback: the ISP ended a frame, reads resume\n");
		}
		rkisp2_params_isr(&rkisp2->params, true);
	}
	spin_unlock(&dmarx->lock);
	return rdbk;
}

/* MI frame ends handled (rkisp2_capture_isr()). */
void rkisp2_dmarx_isr(struct rkisp2_device *rkisp2, u32 status)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;

	spin_lock(&dmarx->lock);
	rkisp2_rdbk_ended(rkisp2, status & ~RKISP2_RDBK_ISP_FRAME);
	spin_unlock(&dmarx->lock);
}

static void rkisp2_rawrd_return_all_buffers(struct rkisp2_dmarx_chan *chan,
					    enum vb2_buffer_state state)
{
	struct rkisp2_buffer *buf;

	spin_lock_irq(&chan->buf_lock);
	if (chan->curr_buf) {
		vb2_buffer_done(&chan->curr_buf->vb.vb2_buf, state);
		chan->curr_buf = NULL;
	}
	while (!list_empty(&chan->buf_queue)) {
		buf = list_first_entry(&chan->buf_queue,
				struct rkisp2_buffer, queue);
		list_del(&buf->queue);
		vb2_buffer_done(&buf->vb.vb2_buf, state);
	}
	chan->queued = 0;
	spin_unlock_irq(&chan->buf_lock);
}

static int rkisp2_rawrd_queue_setup(struct vb2_queue *queue,
				    unsigned int *num_buffers,
				    unsigned int *num_planes,
				    unsigned int sizes[],
				    struct device *alloc_devs[])
{
	struct rkisp2_dmarx_chan *chan = queue->drv_priv;
	const struct v4l2_pix_format_mplane *pix = &chan->pix;

	if (*num_planes && *num_planes != pix->num_planes)
		return -EINVAL;

	*num_planes = pix->num_planes;
	sizes[0] = pix->plane_fmt[0].sizeimage;

	return 0;
}

static int rkisp2_rawrd_buf_prepare(struct vb2_buffer *vb)
{
	struct rkisp2_dmarx_chan *chan = vb->vb2_queue->drv_priv;
	const struct v4l2_pix_format_mplane *pix = &chan->pix;

	if (vb2_plane_size(vb, 0) < pix->plane_fmt[0].sizeimage)
		return -EINVAL;

	vb2_set_plane_payload(vb, 0, pix->plane_fmt[0].sizeimage);
	return 0;
}

static int rkisp2_rawrd_buf_init(struct vb2_buffer *vb)
{
	struct vb2_v4l2_buffer *vbuf = to_vb2_v4l2_buffer(vb);
	struct rkisp2_buffer *buf = container_of(vbuf, struct rkisp2_buffer, vb);

	buf->buff_addr[0] = vb2_dma_contig_plane_dma_addr(vb, 0);
	INIT_LIST_HEAD(&buf->queue);

	return 0;
}

/*
 * Queue a raw buffer. With the ISP idle it is read at once; behind a frame
 * in flight it waits for that frame's end (rkisp2_rdbk_done()).
 */
static void rkisp2_rawrd_buf_queue(struct vb2_buffer *vb)
{
	struct rkisp2_dmarx_chan *chan = vb->vb2_queue->drv_priv;
	struct vb2_v4l2_buffer *vbuf = to_vb2_v4l2_buffer(vb);
	struct rkisp2_buffer *buf = container_of(vbuf, struct rkisp2_buffer, vb);
	struct rkisp2_device *rkisp2 = chan->rkisp2;
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	unsigned long flags;

	spin_lock_irqsave(&dmarx->lock, flags);
	spin_lock(&chan->buf_lock);
	list_add_tail(&buf->queue, &chan->buf_queue);
	chan->queued++;
	spin_unlock(&chan->buf_lock);

	if (chan->streaming) {
		if (dmarx->stalled)
			rkisp2_rdbk_flush(rkisp2);
		else if (rkisp2_rdbk_kick(rkisp2))
			rkisp2->debug.rawrd_kick_idle++;
		else
			rkisp2_rdbk_trim(rkisp2, chan);
	}
	spin_unlock_irqrestore(&dmarx->lock, flags);
}

/* Whether the ISP may still read @chan's buffer of the frame in flight. */
static bool rkisp2_rawrd_reading(struct rkisp2_dmarx_chan *chan)
{
	bool reading;

	spin_lock_irq(&chan->buf_lock);
	reading = chan->curr_buf;
	spin_unlock_irq(&chan->buf_lock);
	return reading;
}

/*
 * How long a stopping rawrd channel waits for the frame in flight to end.
 * The read runs from memory at the ISP's pace (about 15 ms for 8 MPix), so
 * this only expires if the ISP does not end frames at all.
 */
#define RKISP2_RAWRD_STOP_MS	200

/*
 * Make sure the ISP no longer reads @chan's buffer of the frame in flight
 * (stream_lock held, @chan no longer streaming, so no new read starts on
 * it). The buffer goes back to userspace right after, and userspace may
 * free it: REQBUFS(0) unmaps the imported dmabuf from this ISP's IOMMU.
 * A read still running then faults on every burst and the IOMMU cannot
 * stall the ISP any more (dual-ISP stop hang, Dec 13 2026: ISP1 read
 * faults at the start of its raw buffer, then "Enable stall request timed
 * out" and a board lockup).
 *
 * While an output path streams (libcamera stops rawrd before the main
 * path) the frame ends normally and rkisp2_rdbk_retire() wakes us. With no
 * output path the ISP was already stopped and soft reset by
 * rkisp2_isp_stop(), and nothing reads. If the frame does not end in time
 * the ISP is stuck in it: soft reset its input and core, as the stream
 * stop does, before the buffer is returned.
 */
static void rkisp2_rawrd_wait_read(struct rkisp2_dmarx_chan *chan)
{
	struct rkisp2_device *rkisp2 = chan->rkisp2;

	if (!rkisp2_rdbk_capturing(rkisp2))
		return;
	if (wait_event_timeout(rkisp2->dmarx.idle, !rkisp2_rawrd_reading(chan),
			       msecs_to_jiffies(RKISP2_RAWRD_STOP_MS)))
		return;

	rkisp2->debug.rawrd_stop_timeout++;
	dev_warn(rkisp2->dev,
		 "rawrd: the read in flight did not end %u ms after %s stopped: ISP soft reset before its buffer is returned\n",
		 RKISP2_RAWRD_STOP_MS, chan->cfg->name);
	rkisp2_write(rkisp2, RKISP2_CIF_VI_IRCL,
		     RKISP2_CIF_VI_IRCL_MIPI_SW_RST |
		     RKISP2_CIF_VI_IRCL_ISP_SW_RST);
	rkisp2_write(rkisp2, RKISP2_CIF_VI_IRCL, 0x0);
}

static void rkisp2_rawrd_stop_streaming(struct vb2_queue *queue)
{
	struct rkisp2_dmarx_chan *chan = queue->drv_priv;
	struct rkisp2_device *rkisp2 = chan->rkisp2;
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	struct media_entity *entity = &chan->vnode.vdev.entity;

	bool last;

	mutex_lock(&rkisp2->stream_lock);
	spin_lock_irq(&dmarx->lock);
	chan->streaming = false;
	spin_unlock_irq(&dmarx->lock);

	/* the ISP may be reading this channel's buffer: let it finish */
	rkisp2_rawrd_wait_read(chan);

	spin_lock_irq(&dmarx->lock);
	last = !rkisp2_rdbk_streaming(dmarx);
	if (last) {
		dmarx->busy = false;
		dmarx->stalled = false;
		dmarx->wd_retried = false;
		dmarx->hdr_x2 = false;
	}
	spin_unlock_irq(&dmarx->lock);
	/* the watchdog never takes stream_lock */
	if (last)
		cancel_delayed_work_sync(&dmarx->watchdog);
	rkisp2_rawrd_return_all_buffers(chan, VB2_BUF_STATE_ERROR);

	/*
	 * TODO Use stream counter to stop/start all video nodes when all are
	 * started / one is stopped
	 * We only need to clear BIT(30) but we write just BIT(30) anyway so
	 * writing 0 is ok for now
	 */
	rkisp2_write(rkisp2, MI_RD_CTRL2, 0);

	v4l2_pipeline_pm_put(entity);
	pm_runtime_put(rkisp2->dev);
	video_device_pipeline_stop(&chan->vnode.vdev);
	mutex_unlock(&rkisp2->stream_lock);
}

static int rkisp2_rawrd_start_streaming(struct vb2_queue *queue,
					unsigned int count)
{
	struct rkisp2_dmarx_chan *chan = queue->drv_priv;
	struct rkisp2_device *rkisp2 = chan->rkisp2;
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	struct media_entity *entity = &chan->vnode.vdev.entity;
	bool x2;
	int ret;
	u32 val;

	mutex_lock(&rkisp2->stream_lock);

	ret = video_device_pipeline_start(&chan->vnode.vdev, &rkisp2->pipe);
	if (ret)
		goto err_unlock;

	ret = pm_runtime_resume_and_get(rkisp2->dev);
	if (ret < 0)
		goto err_pipeline_stop;

	ret = v4l2_pipeline_pm_get(entity);
	if (ret)
		goto err_pm_put;

	rkisp2_rawrd_config_mi(chan);

	/* The first read: the ISP is idle, as no other channel streams. */
	spin_lock_irq(&dmarx->lock);
	if (!rkisp2_rdbk_streaming(dmarx)) {
		dmarx->busy = false;
		dmarx->stalled = false;
		dmarx->wd_retried = false;
		dmarx->hdr_x2 = READ_ONCE(rawrd_hdr_x2) &&
				dmarx->num_chans > RKISP2_RAWRD1;
	}
	chan->streaming = true;
	if (rkisp2_rdbk_kick(rkisp2))
		rkisp2->debug.rawrd_kick_idle++;
	x2 = dmarx->hdr_x2;
	spin_unlock_irq(&dmarx->lock);

	/*
	 * Enable CSI2 Receiver. Not for two-exposure reads: every write with
	 * the enable starts a read, and here it would start one with no
	 * buffer programmed (the first channel of a pair starts alone) or a
	 * second one behind the read just kicked. Their kick writes the input
	 * mode and the enable (rkisp2_rdbk_trigger_x2()).
	 */
	if (!x2) {
		val = rkisp2_read(rkisp2,  CSI2RX_CTRL0);
		val &= ~SW_IBUF_OP_MODE(0xf);
		val |= SW_IBUF_OP_MODE(RKISP2_IBUF_RDBK_FRAME1) |
		       SW_CSI2RX_EN | SW_DMA_2FRM_MODE(0);
		rkisp2_write(rkisp2, CSI2RX_CTRL0, val);
	}

	mutex_unlock(&rkisp2->stream_lock);
	return 0;

err_pm_put:
	pm_runtime_put(rkisp2->dev);
err_pipeline_stop:
	video_device_pipeline_stop(&chan->vnode.vdev);
err_unlock:
	rkisp2_rawrd_return_all_buffers(chan, VB2_BUF_STATE_QUEUED);
	mutex_unlock(&rkisp2->stream_lock);
	return ret;
}

static const struct vb2_ops rkisp2_rawrd_vb2_ops = {
	.queue_setup = rkisp2_rawrd_queue_setup,
	.buf_prepare = rkisp2_rawrd_buf_prepare,
	.buf_init = rkisp2_rawrd_buf_init,
	.buf_queue = rkisp2_rawrd_buf_queue,
	.start_streaming = rkisp2_rawrd_start_streaming,
	.stop_streaming = rkisp2_rawrd_stop_streaming,
};

static int rkisp2_rawrd_querycap(struct file *file, void *fh,
				 struct v4l2_capability *cap)
{
	struct rkisp2_dmarx_chan *chan = video_drvdata(file);
	struct rkisp2_device *rkisp2 = chan->rkisp2;
	struct video_device *vdev = video_devdata(file);

	strscpy(cap->driver, RKISP2_DRIVER_NAME, sizeof(cap->driver));
	strscpy(cap->card, vdev->name, sizeof(cap->card));
	snprintf(cap->bus_info, sizeof(cap->bus_info),
		 "platform:%s", dev_name(rkisp2->dev));
	cap->capabilities = cap->device_caps | V4L2_CAP_DEVICE_CAPS;

	return 0;
}

static int rkisp2_rawrd_enum_fmt(struct file *file, void *fh,
				 struct v4l2_fmtdesc *f)
{
	if (f->index >= ARRAY_SIZE(rkisp2_rawrd_formats))
		return -EINVAL;

	f->pixelformat = rkisp2_rawrd_formats[f->index].fourcc;
	return 0;
}

static int rkisp2_rawrd_g_fmt(struct file *file, void *fh,
			      struct v4l2_format *f)
{
	struct rkisp2_dmarx_chan *chan = video_drvdata(file);

	f->fmt.pix_mp = chan->pix;
	return 0;
}

static int rkisp2_rawrd_try_fmt_ioctl(struct file *file, void *fh,
				     struct v4l2_format *f)
{
	struct rkisp2_dmarx_chan *chan = video_drvdata(file);

	return rkisp2_rawrd_try_fmt(chan, &f->fmt.pix_mp);
}

static int rkisp2_rawrd_s_fmt(struct file *file, void *fh,
			struct v4l2_format *f)
{
	struct rkisp2_dmarx_chan *chan = video_drvdata(file);
	int ret;

	if (vb2_is_busy(&rkisp2_rawrd_to_node(chan)->buf_queue))
		return -EBUSY;

	ret = rkisp2_rawrd_try_fmt(chan, &f->fmt.pix_mp);
	if (ret)
		return ret;

	chan->pix = f->fmt.pix_mp;
	chan->fmt = rkisp2_rawrd_find_fmt(chan, chan->pix.pixelformat);
	rkisp2_rawrd_update_stride(chan);

	return 0;
}

static const struct v4l2_ioctl_ops rkisp2_rawrd_ioctl_ops = {
	.vidioc_querycap = rkisp2_rawrd_querycap,
	.vidioc_enum_fmt_vid_out = rkisp2_rawrd_enum_fmt,
	.vidioc_g_fmt_vid_out_mplane = rkisp2_rawrd_g_fmt,
	.vidioc_try_fmt_vid_out_mplane = rkisp2_rawrd_try_fmt_ioctl,
	.vidioc_s_fmt_vid_out_mplane = rkisp2_rawrd_s_fmt,
	.vidioc_reqbufs = vb2_ioctl_reqbufs,
	.vidioc_create_bufs = vb2_ioctl_create_bufs,
	.vidioc_prepare_buf = vb2_ioctl_prepare_buf,
	.vidioc_querybuf = vb2_ioctl_querybuf,
	.vidioc_qbuf = vb2_ioctl_qbuf,
	.vidioc_expbuf = vb2_ioctl_expbuf,
	.vidioc_dqbuf = vb2_ioctl_dqbuf,
	.vidioc_streamon = vb2_ioctl_streamon,
	.vidioc_streamoff = vb2_ioctl_streamoff,
};

static const struct v4l2_file_operations rkisp2_rawrd_fops = {
	.owner = THIS_MODULE,
	.open = v4l2_fh_open,
	.release = vb2_fop_release,
	.unlocked_ioctl = video_ioctl2,
	.mmap = vb2_fop_mmap,
	.poll = vb2_fop_poll,
};

static int rkisp2_rawrd_link_validate(struct media_link *link)
{
	// TODO implement this
	return 0;
}

static const struct media_entity_operations rkisp2_rawrd_media_ops = {
	.link_validate = rkisp2_rawrd_link_validate,
};

static void rkisp2_rawrd_media_cleanup(struct rkisp2_dmarx_chan *chan)
{
	struct rkisp2_vdev_node *node = rkisp2_rawrd_to_node(chan);

	if (video_is_registered(&node->vdev)) {
		media_entity_cleanup(&node->vdev.entity);
		vb2_video_unregister_device(&node->vdev);
	} else {
		vb2_queue_release(&node->buf_queue);
		mutex_destroy(&node->vlock);
		return;
	}

	mutex_destroy(&node->vlock);
}

static int rkisp2_rawrd_media_init(struct rkisp2_dmarx_chan *chan)
{
	struct rkisp2_device *rkisp2 = chan->rkisp2;
	struct rkisp2_vdev_node *node = rkisp2_rawrd_to_node(chan);
	struct video_device *vdev = &node->vdev;
	struct vb2_queue *q = &node->buf_queue;
	int ret;

	mutex_init(&node->vlock);
	strscpy(vdev->name, chan->cfg->name, sizeof(vdev->name));
	vdev->ioctl_ops = &rkisp2_rawrd_ioctl_ops;
	vdev->fops = &rkisp2_rawrd_fops;
	vdev->release = video_device_release_empty;
	vdev->vfl_dir = VFL_DIR_TX;
	vdev->minor = -1;
	vdev->v4l2_dev = &rkisp2->v4l2_dev;
	vdev->lock = &node->vlock;
	vdev->device_caps = V4L2_CAP_VIDEO_OUTPUT_MPLANE |
			    V4L2_CAP_STREAMING | V4L2_CAP_IO_MC;
	vdev->entity.ops = &rkisp2_rawrd_media_ops;
	video_set_drvdata(vdev, chan);

	q->type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
	q->io_modes = VB2_MMAP | VB2_DMABUF;
	q->drv_priv = chan;
	q->ops = &rkisp2_rawrd_vb2_ops;
	q->mem_ops = &vb2_dma_contig_memops;
	q->gfp_flags = GFP_DMA32;
	q->buf_struct_size = sizeof(struct rkisp2_buffer);
	q->timestamp_flags = V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC;
	q->min_queued_buffers = 1;
	q->lock = &node->vlock;
	q->dev = rkisp2->dev;

	ret = vb2_queue_init(q);
	if (ret) {
		dev_err(rkisp2->dev, "rawrd vb2 init failed (%d)\n", ret);
		return ret;
	}

	vdev->queue = q;
	vdev->entity.function = MEDIA_ENT_F_IO_V4L;
	node->pad.flags = MEDIA_PAD_FL_SOURCE;

	ret = media_entity_pads_init(&vdev->entity, 1, &node->pad);
	if (ret)
		return ret;

	ret = video_register_device(vdev, VFL_TYPE_VIDEO, -1);
	if (ret) {
		dev_err(rkisp2->dev, "failed to register %s (%d)\n",
			vdev->name, ret);
		return ret;
	}

	return 0;
}

int rkisp2_dmarx_register(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	unsigned int i;
	int ret;

	dmarx->num_chans = RKISP2_RAWRD_MAX;
	ret = rkisp2_rdbk_init(rkisp2);
	if (ret) {
		dmarx->num_chans = 0;
		return ret;
	}

	for (i = 0; i < dmarx->num_chans; i++) {
		struct rkisp2_dmarx_chan *chan = &dmarx->chan[i];

		chan->rkisp2 = rkisp2;
		chan->cfg = &rkisp2_rawrd_cfgs[i];
		chan->fmts = rkisp2_rawrd_formats;
		chan->fmt_cnt = ARRAY_SIZE(rkisp2_rawrd_formats);
		chan->id = i;
		spin_lock_init(&chan->buf_lock);
		INIT_LIST_HEAD(&chan->buf_queue);
		rkisp2_rawrd_set_default_pix(chan);

		ret = rkisp2_rawrd_media_init(chan);
		if (ret)
			goto err_cleanup;
	}

	return 0;

err_cleanup:
	while (i--) {
		struct rkisp2_dmarx_chan *chan = &dmarx->chan[i];

		rkisp2_rawrd_media_cleanup(chan);
	}
	dmarx->num_chans = 0;
	rkisp2_rdbk_cleanup(rkisp2);
	return ret;
}

void rkisp2_dmarx_unregister(struct rkisp2_device *rkisp2)
{
	struct rkisp2_dmarx *dmarx = &rkisp2->dmarx;
	unsigned int i;

	for (i = 0; i < dmarx->num_chans; i++)
		rkisp2_rawrd_media_cleanup(&dmarx->chan[i]);

	dmarx->num_chans = 0;
	rkisp2_rdbk_cleanup(rkisp2);
}
