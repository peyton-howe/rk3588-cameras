// SPDX-License-Identifier: (GPL-2.0-or-later OR MIT)
/*
 * Rockchip ISP2 Driver - Stats subdevice
 *
 * Copyright (C) 2017 Rockchip Electronics Co., Ltd.
 * Copyright (C) 2026 Ideas on Board Oy.
 */

#include <linux/ktime.h>
#include <linux/math64.h>
#include <linux/moduleparam.h>

#include <media/v4l2-common.h>
#include <media/v4l2-event.h>
#include <media/v4l2-ioctl.h>
#include <media/v4l2-isp.h>
#include <media/videobuf2-core.h>
#include <media/videobuf2-vmalloc.h>

#include "rkisp2-common.h"

#define RKISP2_STATS_DEV_NAME	RKISP2_DRIVER_NAME "_stats"

/*
 * The RAWAF 15x15 grid is 900 RAM port reads at frame end, about 186 us in
 * the hard IRQ (stage 8 V8), so it is read only for the frames whose params
 * ask for it (RKISP2_PARAMS_FL_AF_GRID). rawaf_grid=N is a global override
 * that never reads it, even when asked; the window B sums, int_state and
 * done are read either way. Writable at runtime, latched per stats stream
 * at stream on, so a stream never switches mid-way.
 */
static bool rawaf_grid = true;
module_param(rawaf_grid, bool, 0644);
MODULE_PARM_DESC(rawaf_grid,
		 "Read the RAWAF 15x15 grid on the frames whose params ask for it; N: never (latched at stats stream on, default Y)");

/*
 * TEMPORARY: hard IRQ time of the ISP interrupt, of the frame end stats
 * read and of the RAWAF read in it, since the last stats stream on (module
 * wide, the last device streaming). Read-only, world readable:
 * /sys/module/<module>/parameters/isr_time.
 */
struct rkisp2_isr_time {
	u64 n, sum, max;
};

static struct rkisp2_isr_time rkisp2_isr_time[RKISP2_ISR_TIME_NUM];

void rkisp2_isr_time_add(enum rkisp2_isr_time_id id, u64 ns)
{
	struct rkisp2_isr_time *t = &rkisp2_isr_time[id];

	t->n++;
	t->sum += ns;
	if (ns > t->max)
		t->max = ns;
}

static int rkisp2_isr_time_get(char *buf, const struct kernel_param *kp)
{
	static const char * const names[RKISP2_ISR_TIME_NUM] = {
		[RKISP2_ISR_TIME_ISP] = "isp",
		[RKISP2_ISR_TIME_EOF] = "eof",
		[RKISP2_ISR_TIME_AF] = "af",
	};
	int len = 0;
	unsigned int i;

	for (i = 0; i < RKISP2_ISR_TIME_NUM; i++) {
		u64 n = READ_ONCE(rkisp2_isr_time[i].n);
		u64 sum = READ_ONCE(rkisp2_isr_time[i].sum);

		len += scnprintf(buf + len, PAGE_SIZE - len,
				 "%s n=%llu sum_ns=%llu avg_ns=%llu max_ns=%llu\n",
				 names[i], n, sum, n ? div64_u64(sum, n) : 0,
				 READ_ONCE(rkisp2_isr_time[i].max));
	}
	return len;
}

static const struct kernel_param_ops rkisp2_isr_time_ops = {
	.get = rkisp2_isr_time_get,
};

module_param_cb(isr_time, &rkisp2_isr_time_ops, NULL, 0444);
MODULE_PARM_DESC(isr_time,
		 "TEMPORARY: ISP hard IRQ, frame end stats and RAWAF read times since the last stats stream on (read-only)");

/*
 * Measure-done flag, bit 31 of the measurement engines' CTRL registers
 * (vendor ISP3X_3A_MEAS_DONE). Writing the read value back clears it.
 */
#define RKISP2_STATS_MEAS_DONE	BIT(31)

#define RKISP2_STATS_BLOCK_INFO(block, data) \
	[RKISP2_STATS_BLOCK_ ## block] = { \
		.size = sizeof(struct rkisp2_stats_ ## data), \
	}

static const struct v4l2_isp_stats_block_type_info
rkisp2_stats_blocks_info[] = {
	RKISP2_STATS_BLOCK_INFO(AE_LITE, ae_lite),
	RKISP2_STATS_BLOCK_INFO(HIST_LITE, hist),
	RKISP2_STATS_BLOCK_INFO(HIST_BIG0, hist),
	RKISP2_STATS_BLOCK_INFO(HIST_BIG1, hist),
	RKISP2_STATS_BLOCK_INFO(HIST_BIG2, hist),
	RKISP2_STATS_BLOCK_INFO(AWB, awb),
	RKISP2_STATS_BLOCK_INFO(BLS, bls),
	RKISP2_STATS_BLOCK_INFO(RAWAWB, rawawb),
	RKISP2_STATS_BLOCK_INFO(RAWAE1, ae_big),
	RKISP2_STATS_BLOCK_INFO(RAWAE2, ae_big),
	RKISP2_STATS_BLOCK_INFO(RAWAE3, ae_big),
	RKISP2_STATS_BLOCK_INFO(RAWAF, af),
	RKISP2_STATS_BLOCK_INFO(DHAZ, dhaz),
};

/*
 * We only need one instance of hist here since it's only for accessing the
 * members of the union
 */
union rkisp2_stats_block {
	struct v4l2_isp_block_header header;
	struct rkisp2_stats_ae_lite ae_lite;
	struct rkisp2_stats_hist hist;
	struct rkisp2_stats_awb awb;
	struct rkisp2_stats_bls bls;
	struct rkisp2_stats_rawawb rawawb;
	struct rkisp2_stats_ae_big ae_big;
	struct rkisp2_stats_af af;
	struct rkisp2_stats_dhaz dhaz;
};

#define rkisp2_init_stats_block(rkisp2, buf, type)			\
	((union rkisp2_stats_block *)					\
	v4l2_isp_stats_init_block((rkisp2)->dev, (buf),			\
				  rkisp2_stats_blocks_info,		\
				  ARRAY_SIZE(rkisp2_stats_blocks_info),	\
				  (type), RKISP2_STATS_MAX_SIZE))

static int rkisp2_stats_enum_fmt_meta_cap(struct file *file, void *priv,
					  struct v4l2_fmtdesc *f)
{
	if (f->index)
		return -EINVAL;

	f->pixelformat = V4L2_META_FMT_RKISP2_STATS;
	/* See rkisp2_params_enum_fmt_meta_out() */
	strscpy(f->description, "Rockchip ISP2 3A Statistics",
		sizeof(f->description));

	return 0;
}

static int rkisp2_stats_g_fmt_meta_cap(struct file *file, void *priv,
				       struct v4l2_format *f)
{
	static const struct v4l2_meta_format mfmt = {
		.dataformat = V4L2_META_FMT_RKISP2_STATS,
		.buffersize = v4l2_isp_buffer_size(RKISP2_STATS_MAX_SIZE)
	};

	f->fmt.meta = mfmt;

	return 0;
}

static int rkisp2_stats_querycap(struct file *file,
				 void *priv, struct v4l2_capability *cap)
{
	struct video_device *vdev = video_devdata(file);

	strscpy(cap->driver, RKISP2_DRIVER_NAME, sizeof(cap->driver));
	strscpy(cap->card, vdev->name, sizeof(cap->card));

	return 0;
}

static const struct v4l2_ioctl_ops rkisp2_stats_ioctl = {
	.vidioc_reqbufs = vb2_ioctl_reqbufs,
	.vidioc_querybuf = vb2_ioctl_querybuf,
	.vidioc_create_bufs = vb2_ioctl_create_bufs,
	.vidioc_qbuf = vb2_ioctl_qbuf,
	.vidioc_dqbuf = vb2_ioctl_dqbuf,
	.vidioc_prepare_buf = vb2_ioctl_prepare_buf,
	.vidioc_expbuf = vb2_ioctl_expbuf,
	.vidioc_streamon = vb2_ioctl_streamon,
	.vidioc_streamoff = vb2_ioctl_streamoff,
	.vidioc_enum_fmt_meta_cap = rkisp2_stats_enum_fmt_meta_cap,
	.vidioc_g_fmt_meta_cap = rkisp2_stats_g_fmt_meta_cap,
	.vidioc_s_fmt_meta_cap = rkisp2_stats_g_fmt_meta_cap,
	.vidioc_try_fmt_meta_cap = rkisp2_stats_g_fmt_meta_cap,
	.vidioc_querycap = rkisp2_stats_querycap,
	.vidioc_subscribe_event = v4l2_ctrl_subscribe_event,
	.vidioc_unsubscribe_event = v4l2_event_unsubscribe,
};

static const struct v4l2_file_operations rkisp2_stats_fops = {
	.mmap = vb2_fop_mmap,
	.unlocked_ioctl = video_ioctl2,
	.poll = vb2_fop_poll,
	.open = v4l2_fh_open,
	.release = vb2_fop_release
};

static int rkisp2_stats_vb2_queue_setup(struct vb2_queue *vq,
					unsigned int *num_buffers,
					unsigned int *num_planes,
					unsigned int sizes[],
					struct device *alloc_devs[])
{
	/* TODO num_buffers */

	*num_planes = 1;

	sizes[0] = v4l2_isp_buffer_size(RKISP2_STATS_MAX_SIZE);

	return 0;
}

static void rkisp2_stats_vb2_buf_queue(struct vb2_buffer *vb)
{
	struct vb2_v4l2_buffer *vbuf = to_vb2_v4l2_buffer(vb);
	struct rkisp2_buffer *stats_buf =
		container_of(vbuf, struct rkisp2_buffer, vb);
	struct vb2_queue *vq = vb->vb2_queue;
	struct rkisp2_stats *stats_dev = vq->drv_priv;

	spin_lock_irq(&stats_dev->lock);
	list_add_tail(&stats_buf->queue, &stats_dev->stat);
	spin_unlock_irq(&stats_dev->lock);
}

static int rkisp2_stats_vb2_buf_prepare(struct vb2_buffer *vb)
{
	if (vb2_plane_size(vb, 0) < v4l2_isp_buffer_size(RKISP2_STATS_MAX_SIZE))
		return -EINVAL;

	vb2_set_plane_payload(vb, 0, v4l2_isp_buffer_size(RKISP2_STATS_MAX_SIZE));

	return 0;
}

static int rkisp2_stats_vb2_start_streaming(struct vb2_queue *vq, unsigned int count)
{
	struct rkisp2_stats *stats = vq->drv_priv;

	stats->cur_buf = NULL;
	stats->awb_window_offset = 0;
	stats->rawaf_grid = READ_ONCE(rawaf_grid);
	memset(rkisp2_isr_time, 0, sizeof(rkisp2_isr_time));

	return 0;
}

static void rkisp2_stats_vb2_stop_streaming(struct vb2_queue *vq)
{
	struct rkisp2_stats *stats = vq->drv_priv;
	struct rkisp2_buffer *buf;
	LIST_HEAD(tmp_list);

	spin_lock_irq(&stats->lock);
	list_splice_init(&stats->stat, &tmp_list);
	spin_unlock_irq(&stats->lock);

	list_for_each_entry(buf, &tmp_list, queue)
		vb2_buffer_done(&buf->vb.vb2_buf, VB2_BUF_STATE_ERROR);

	if (stats->cur_buf != NULL) {
		vb2_buffer_done(&stats->cur_buf->vb.vb2_buf, VB2_BUF_STATE_ERROR);
		stats->cur_buf = NULL;
	}
}

static const struct vb2_ops rkisp2_stats_vb2_ops = {
	.queue_setup = rkisp2_stats_vb2_queue_setup,
	.buf_queue = rkisp2_stats_vb2_buf_queue,
	.buf_prepare = rkisp2_stats_vb2_buf_prepare,
	.start_streaming = rkisp2_stats_vb2_start_streaming,
	.stop_streaming = rkisp2_stats_vb2_stop_streaming,
};

static int
rkisp2_stats_init_vb2_queue(struct vb2_queue *q, struct rkisp2_stats *stats)
{
	struct rkisp2_vdev_node *node;

	node = container_of(q, struct rkisp2_vdev_node, buf_queue);

	q->type = V4L2_BUF_TYPE_META_CAPTURE;
	q->io_modes = VB2_MMAP | VB2_DMABUF;
	q->drv_priv = stats;
	q->ops = &rkisp2_stats_vb2_ops;
	q->mem_ops = &vb2_vmalloc_memops;
	q->buf_struct_size = sizeof(struct rkisp2_buffer);
	q->timestamp_flags = V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC;
	q->lock = &node->vlock;
	q->dev = stats->rkisp2->dev;

	return vb2_queue_init(q);
}

static void rkisp2_stats_get_rawae_lite(struct rkisp2_stats *stats,
					u32 status,
					struct v4l2_isp_buffer *pbuf)
{
	struct rkisp2_device *rkisp2 = stats->rkisp2;
	union rkisp2_stats_block *block;
	struct rkisp2_stats_ae_lite *ae_lite;
	unsigned int i;
	u32 val;

	block = rkisp2_init_stats_block(rkisp2, pbuf,
					RKISP2_STATS_BLOCK_AE_LITE);
	if (IS_ERR(block))
		return;

	ae_lite = &block->ae_lite;

	/* TODO figure out what the other channels are for */
	if (!(status & ISP2X_3A_RAWAE_CH0))
		return;

	if (rkisp2_is_unite(rkisp2)) {
		/*
		 * Each core measured half of the frame with half cells. Two
		 * half cells make one cell of the 5x5 grid: average them.
		 */
		u32 sum_r[RKISP2_ISP_AE_MEAN_MAX_LITE] = { };
		u32 sum_g[RKISP2_ISP_AE_MEAN_MAX_LITE] = { };
		u32 sum_b[RKISP2_ISP_AE_MEAN_MAX_LITE] = { };
		unsigned int core;

		for (core = 0; core < 2; core++) {
			for (i = 0; i < RKISP2_ISP_AE_MEAN_MAX_LITE; i++) {
				unsigned int dst = (i / 5) * 5 +
					rkisp2_unite_col(core, i % 5, 5);

				val = rkisp2_read_core(rkisp2, core,
						       ISP_RAWAE_LITE_RO_MEAN(i));
				sum_r[dst] += ISP3X_RAWAE_LITE_RO_MEAN_R(val);
				sum_g[dst] += ISP3X_RAWAE_LITE_RO_MEAN_G(val);
				sum_b[dst] += ISP3X_RAWAE_LITE_RO_MEAN_B(val);
			}
		}

		for (i = 0; i < RKISP2_ISP_AE_MEAN_MAX_LITE; i++) {
			ae_lite->exp_mean_r[i] = sum_r[i] / 2;
			ae_lite->exp_mean_g[i] = sum_g[i] / 2;
			ae_lite->exp_mean_b[i] = sum_b[i] / 2;
		}
	} else {
		for (i = 0; i < RKISP2_ISP_AE_MEAN_MAX_LITE; i++) {
			val = rkisp2_read(rkisp2, ISP_RAWAE_LITE_RO_MEAN(i));
			ae_lite->exp_mean_r[i] = ISP3X_RAWAE_LITE_RO_MEAN_R(val);
			ae_lite->exp_mean_g[i] = ISP3X_RAWAE_LITE_RO_MEAN_G(val);
			ae_lite->exp_mean_b[i] = ISP3X_RAWAE_LITE_RO_MEAN_B(val);
		}
	}

	/*
	 * The done bit is never set in the register; set it here to signal
	 * done to userspace
	 */
	ae_lite->done = 1;
}

static void rkisp2_stats_hist_read(struct rkisp2_stats *stats, u32 reg_base,
				   struct v4l2_isp_buffer *pbuf,
				   enum rkisp2_stats_block_type type)
{
	struct rkisp2_device *rkisp2 = stats->rkisp2;
	unsigned int i, core;
	u32 val, done;
	unsigned int ctrl = reg_base + ISP_RAWHIST_BIG_CTRL;
	union rkisp2_stats_block *block;
	struct rkisp2_stats_hist *hist;

	block = rkisp2_init_stats_block(rkisp2, pbuf, type);
	if (IS_ERR(block))
		return;

	hist = &block->hist;

	/*
	 * TODO Figure out how the done bit works (it doesn't seem to ever be
	 * set)
	 */
	done = ISP_RAWHIST_CTRL_MEAS_DONE;
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++)
		done &= rkisp2_read_core(rkisp2, core, ctrl);
	hist->done = done ? 1 : 0;
	if (!done)
		return;

	rkisp2_write(rkisp2, reg_base + ISP_RAWHIST_BIG_HRAM_CTRL,
		     ISP_RAWHIST_RAM_OFFSET(0));

	/* The cores measured half of the frame each: add the bins. */
	memset(hist->hist_bins, 0, sizeof(hist->hist_bins));
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		for (i = 0; i < RKISP2_ISP_HIST_BIN_N_MAX; i++) {
			val = rkisp2_read_core(rkisp2, core,
					       reg_base + ISP_RAWHIST_BIG_RO_BASE_BIN);
			hist->hist_bins[i] += val;
		}
	}

	/* Set the done bit */
	val = rkisp2_read(rkisp2, ctrl);
	rkisp2_write(rkisp2, ctrl, val | ISP_RAWHIST_CTRL_MEAS_DONE);
}

static void rkisp2_stats_get_hist(struct rkisp2_stats *stats,
				  u32 status,
				  struct v4l2_isp_buffer *pbuf)
{
	/*
	 * It seems that big only triggers the big interrupt, and lite only
	 * triggers the ch0 interrupts. ch1 and ch2 interrupts are therefore
	 * unknown, and we need to check the done bits of every big module to
	 * determine which to process
	 */

	/*
	 * It looks like we get separate interrupts for big in big-mode (ie.
	 * using the 15x15 grid) and for non-big stuff
	 */

	if (status & ISP2X_3A_RAWHIST_CH0) {
		stats->rkisp2->debug.stats3a_hist_ch0_count++;
		rkisp2_stats_hist_read(stats, ISP_RAWHIST_LITE_BASE, pbuf,
				       RKISP2_STATS_BLOCK_HIST_LITE);
	}

	if (status & ISP2X_3A_RAWHIST_BIG) {
		stats->rkisp2->debug.stats3a_hist_big_count++;
		rkisp2_stats_hist_read(stats, ISP_RAWHIST_BIG1_BASE, pbuf,
				       RKISP2_STATS_BLOCK_HIST_BIG0);
		rkisp2_stats_hist_read(stats, ISP_RAWHIST_BIG2_BASE, pbuf,
				       RKISP2_STATS_BLOCK_HIST_BIG1);
		rkisp2_stats_hist_read(stats, ISP_RAWHIST_BIG3_BASE, pbuf,
				       RKISP2_STATS_BLOCK_HIST_BIG2);
	}

}

/*
 * Full ISP30 AWB sums, the registers of vendor
 * rkisp_stats_get_rawawb_meas_reg() other than the block RAM. Called with
 * the measure-done bit set on every core, before it is cleared. Each core
 * measured its half of the windows, so the cores' values add up.
 */
static void rkisp2_stats_rawawb_sums(struct rkisp2_device *rkisp2,
				     struct rkisp2_stats_rawawb *awb)
{
	struct v4l2_isp_block_header header = awb->header;
	unsigned int i, core;
	u32 val;

	memset(awb, 0, sizeof(*awb));
	awb->header = header;
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		for (i = 0; i < RKISP2_RAWAWB_REGION_NUM; i++) {
			u32 off = 0x30 * i;

			awb->sum_rgain_nor[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_SUM_RGAIN_NOR_0 + off);
			awb->sum_bgain_nor[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_SUM_BGAIN_NOR_0 + off);
			awb->wp_num_nor[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_WP_NUM_NOR_0 + off);
			awb->sum_rgain_big[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_SUM_RGAIN_BIG_0 + off);
			awb->sum_bgain_big[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_SUM_BGAIN_BIG_0 + off);
			awb->wp_num_big[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_WP_NUM_BIG_0 + off);
			awb->wp_num2[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_WPNUM2_0 + 4 * i);
		}

		for (i = 0; i < RKISP2_RAWAWB_MULTIWINDOW_NUM; i++) {
			u32 off = 0x30 * i;

			awb->sum_r_nor_multiwindow[i] += rkisp2_read_core(rkisp2,
				core, ISP3X_RAWAWB_SUM_R_NOR_MULTIWINDOW0 + off);
			awb->sum_b_nor_multiwindow[i] += rkisp2_read_core(rkisp2,
				core, ISP3X_RAWAWB_SUM_B_NOR_MULTIWINDOW0 + off);
			awb->wp_nm_nor_multiwindow[i] += rkisp2_read_core(rkisp2,
				core, ISP3X_RAWAWB_WP_NM_NOR_MULTIWINDOW0 + off);
			awb->sum_r_big_multiwindow[i] += rkisp2_read_core(rkisp2,
				core, ISP3X_RAWAWB_SUM_R_BIG_MULTIWINDOW0 + off);
			awb->sum_b_big_multiwindow[i] += rkisp2_read_core(rkisp2,
				core, ISP3X_RAWAWB_SUM_B_BIG_MULTIWINDOW0 + off);
			awb->wp_nm_big_multiwindow[i] += rkisp2_read_core(rkisp2,
				core, ISP3X_RAWAWB_WP_NM_BIG_MULTIWINDOW0 + off);
		}

		for (i = 0; i < RKISP2_RAWAWB_EXC_STAT_NUM; i++) {
			u32 off = 0x10 * i;

			awb->sum_r_exc[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_SUM_R_EXC0 + off);
			awb->sum_b_exc[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_SUM_B_EXC0 + off);
			awb->wp_nm_exc[i] += rkisp2_read_core(rkisp2, core,
				ISP3X_RAWAWB_WP_NM_EXC0 + off);
		}

		for (i = 0; i < RKISP2_RAWAWB_YHIST_NUM / 2; i++) {
			val = rkisp2_read_core(rkisp2, core,
					       ISP3X_RAWAWB_Y_HIST01 + 4 * i);
			awb->yhist_bin[2 * i] += val & 0xffff;
			awb->yhist_bin[2 * i + 1] += val >> 16;
		}
	}
	awb->done = 1;
}

static void rkisp2_stats_get_rawawb(struct rkisp2_stats *stats,
				    u32 status,
				    struct v4l2_isp_buffer *pbuf)
{
	struct rkisp2_device *rkisp2 = stats->rkisp2;
	union rkisp2_stats_block *block;
	struct rkisp2_stats_awb *awb;
	struct rkisp2_stats_rawawb *full = NULL;
	unsigned int ctrl = ISP21_RAWAWB_CTRL;
	unsigned int i, core;
	u32 val1, val2;
	u32 done;

	block = rkisp2_init_stats_block(rkisp2, pbuf, RKISP2_STATS_BLOCK_AWB);
	if (IS_ERR(block))
		return;

	awb = &block->awb;

	/* The full AWB block, only while RKISP2_PARAMS_BLOCK_RAWAWB owns it. */
	if (rkisp2->params.meas_stats & RKISP2_MEAS_RAWAWB) {
		block = rkisp2_init_stats_block(rkisp2, pbuf,
						RKISP2_STATS_BLOCK_RAWAWB);
		if (!IS_ERR(block))
			full = &block->rawawb;
	}

	if (!(status & ISP2X_3A_RAWAWB))
		return;

	rkisp2->debug.stats3a_awb_count++;

	done = ISP3X_RAWAWB_CTRL_MEAS_DONE;
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++)
		done &= rkisp2_read_core(rkisp2, core, ctrl);
	awb->done = done ? 1 : 0;
	if (!done)
		return;

	rkisp2->debug.stats3a_awb_done_count++;

	if (full)
		rkisp2_stats_rawawb_sums(rkisp2, full);

	/*
	 * In unite mode each core counted half of the frame with half cells,
	 * and two half cells make one cell of the 15x15 grid: add them.
	 */
	memset(awb->counts_r, 0, sizeof(awb->counts_r));
	memset(awb->counts_g, 0, sizeof(awb->counts_g));
	memset(awb->counts_b, 0, sizeof(awb->counts_b));
	memset(awb->counts_w, 0, sizeof(awb->counts_w));
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		for (i = 0; i < RKISP2_ISP_AWB_COUNTS_SIZE; i++) {
			unsigned int dst = i;

			if (rkisp2_is_unite(rkisp2))
				dst = (i / 15) * 15 +
				      rkisp2_unite_col(core, i % 15, 15);

			val1 = rkisp2_read_core(rkisp2, core,
						ISP21_RAWAWB_RAM_DATA_BASE);
			val2 = rkisp2_read_core(rkisp2, core,
						ISP21_RAWAWB_RAM_DATA_BASE);
			awb->counts_r[dst] += (val2 >> 4) & 0x3ffff;
			awb->counts_g[dst] += (val1 >> 18) | ((val2 & 0xf) << 14);
			awb->counts_b[dst] += val1 & 0x3ffff;
			awb->counts_w[dst] += val2 >> 22;
		}
	}

	/*
	 * Clear the done bit (reference says write 0 but writing 1 seems to be
	 * the correct reset, plus all the other stats 3a write 1 to reset)
	 */
	val1 = rkisp2_read(rkisp2, ctrl);
	rkisp2_write(rkisp2, ctrl, val1 | ISP3X_RAWAWB_CTRL_MEAS_DONE);
}

/*
 * One big AE engine's results, the registers vendor
 * rkisp_stats_get_rawaebig_meas_reg() reads: four subwindow sums per color
 * and 225 reads of the mean port (G 12 bits, B and R 10 bits). Called with
 * the measure-done bit set on every core. In unite mode the subwindow sums
 * add up and the grid cells are averaged from their two half cells (as for
 * AE lite); entries past the n x n grid are left 0.
 */
static void rkisp2_stats_ae_big_read(struct rkisp2_device *rkisp2, u32 base,
				     struct rkisp2_stats_ae_big *ae)
{
	static const u8 ae_wnd_num[] = { 1, 5, 15, 15 };
	struct v4l2_isp_block_header header = ae->header;
	unsigned int i, core, n, dst;
	bool unite = rkisp2_is_unite(rkisp2);
	u32 val;

	memset(ae, 0, sizeof(*ae));
	ae->header = header;

	/* The grid the engine runs, from its CTRL (bits 2:1). */
	n = ae_wnd_num[(rkisp2_read_core(rkisp2, 0,
					 base + ISP3X_RAWAE_BIG_CTRL) >> 1) & 3];

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		for (i = 0; i < RKISP2_AE_BIG_SUBWIN_NUM; i++) {
			ae->sumr[i] += rkisp2_read_core(rkisp2, core,
				base + ISP3X_RAWAE_BIG_WND1_SUMR + 4 * i);
			ae->sumg[i] += rkisp2_read_core(rkisp2, core,
				base + ISP3X_RAWAE_BIG_WND1_SUMG + 4 * i);
			ae->sumb[i] += rkisp2_read_core(rkisp2, core,
				base + ISP3X_RAWAE_BIG_WND1_SUMB + 4 * i);
		}

		for (i = 0; i < RKISP2_ISP_AE_MEAN_MAX_BIG; i++) {
			val = rkisp2_read_core(rkisp2, core,
					base + ISP3X_RAWAE_BIG_RO_MEAN_BASE_ADDR);
			if (!unite) {
				dst = i;
			} else if (i < n * n) {
				dst = (i / n) * n +
				      rkisp2_unite_col(core, i % n, n);
			} else {
				continue;
			}
			/* Two half cells of at most 12 bits fit in 16 bits. */
			ae->mean_g[dst] += val & 0xfff;
			ae->mean_b[dst] += (val >> 12) & 0x3ff;
			ae->mean_r[dst] += (val >> 22) & 0x3ff;
		}
	}

	if (unite) {
		for (i = 0; i < n * n; i++) {
			ae->mean_r[i] /= 2;
			ae->mean_g[i] /= 2;
			ae->mean_b[i] /= 2;
		}
	}
	ae->done = 1;
}

/*
 * The big AE engines a params block enabled. Vendor reads rawae1 on 3A
 * CH1, rawae2 on CH2 and rawae3 on RAWAE_BIG, each only with its
 * measure-done bit set, and clears that bit by writing CTRL back.
 */
static void rkisp2_stats_get_ae_big(struct rkisp2_stats *stats, u32 status,
				    struct v4l2_isp_buffer *pbuf)
{
	static const struct {
		u32 type;
		u32 base;
		u32 irq;
		u32 meas;
	} engines[] = {
		{ RKISP2_STATS_BLOCK_RAWAE1, ISP3X_RAWAE_BIG2_BASE,
		  ISP2X_3A_RAWAE_CH1, RKISP2_MEAS_RAWAE1 },
		{ RKISP2_STATS_BLOCK_RAWAE2, ISP3X_RAWAE_BIG3_BASE,
		  ISP2X_3A_RAWAE_CH2, RKISP2_MEAS_RAWAE2 },
		{ RKISP2_STATS_BLOCK_RAWAE3, ISP3X_RAWAE_BIG1_BASE,
		  ISP2X_3A_RAWAE_BIG, RKISP2_MEAS_RAWAE3 },
	};
	struct rkisp2_device *rkisp2 = stats->rkisp2;
	union rkisp2_stats_block *block;
	unsigned int e, core;
	u32 ctrl[2], done;

	for (e = 0; e < ARRAY_SIZE(engines); e++) {
		u32 reg = engines[e].base + ISP3X_RAWAE_BIG_CTRL;

		if (!(rkisp2->params.meas_stats & engines[e].meas))
			continue;

		block = rkisp2_init_stats_block(rkisp2, pbuf, engines[e].type);
		if (IS_ERR(block))
			continue;
		block->ae_big.done = 0;

		if (!(status & engines[e].irq))
			continue;

		done = RKISP2_STATS_MEAS_DONE;
		for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
			ctrl[core] = rkisp2_read_core(rkisp2, core, reg);
			done &= ctrl[core];
		}
		if (!done)
			continue;

		rkisp2_stats_ae_big_read(rkisp2, engines[e].base,
					 &block->ae_big);

		for (core = 0; core < rkisp2_num_cores(rkisp2); core++)
			rkisp2_write_core(rkisp2, core, reg, ctrl[core]);
	}
}

/*
 * AF results, the registers vendor rkisp_stats_get_rawaf_meas_reg() reads:
 * window B sums, the interrupt state, and four reads of the RAM port per
 * cell of the 15x15 grid (v1, v2, h1, h2). Called with the measure-done
 * bit set on every core. In unite mode the window B sums add up, the
 * states are ORed and each grid cell is the sum of its two half cells.
 */
static void rkisp2_stats_af_read(struct rkisp2_device *rkisp2,
				 struct rkisp2_stats_af *af, bool grid)
{
	struct v4l2_isp_block_header header = af->header;
	unsigned int i, core, dst;

	memset(af, 0, sizeof(*af));
	af->header = header;

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		af->afm_sum_b += rkisp2_read_core(rkisp2, core,
						  ISP3X_RAWAF_SUM_B);
		af->afm_lum_b += rkisp2_read_core(rkisp2, core,
						  ISP3X_RAWAF_LUM_B);
		af->int_state |= rkisp2_read_core(rkisp2, core,
						  ISP3X_RAWAF_INT_STATE);
		af->highlit_cnt_winb += rkisp2_read_core(rkisp2, core,
					ISP3X_RAWAF_HIGHLIT_CNT_WINB);

		/* Not asked for, or rawaf_grid=N: cells stay 0. */
		if (!grid)
			continue;

		for (i = 0; i < RKISP2_AF_GRID_NUM; i++) {
			dst = i;
			if (rkisp2_is_unite(rkisp2))
				dst = (i / 15) * 15 +
				      rkisp2_unite_col(core, i % 15, 15);
			af->cells[dst].v1 += rkisp2_read_core(rkisp2, core,
							ISP3X_RAWAF_RAM_DATA);
			af->cells[dst].v2 += rkisp2_read_core(rkisp2, core,
							ISP3X_RAWAF_RAM_DATA);
			af->cells[dst].h1 += rkisp2_read_core(rkisp2, core,
							ISP3X_RAWAF_RAM_DATA);
			af->cells[dst].h2 += rkisp2_read_core(rkisp2, core,
							ISP3X_RAWAF_RAM_DATA);
		}
	}
	af->done = 1;
	af->grid = grid;
}

/*
 * AF, while a RAWAF params block has it on. Vendor reads it at every frame
 * end with its done bit set (no 3A interrupt bit), and clears that bit by
 * writing CTRL back.
 */
static void rkisp2_stats_get_af(struct rkisp2_stats *stats,
				struct v4l2_isp_buffer *pbuf)
{
	struct rkisp2_device *rkisp2 = stats->rkisp2;
	struct rkisp2_params *params = &rkisp2->params;
	union rkisp2_stats_block *block;
	unsigned int core;
	u32 ctrl[2], done;
	bool grid;
	u64 t0;

	if (!(params->meas_stats & RKISP2_MEAS_RAWAF))
		return;

	/*
	 * This frame's grid request, if any. Frame n's params go in at frame
	 * n - 1's end, after its stats (rkisp2_isp_isr()), and n + 1's only
	 * after these, so a request for n is still here. One for another
	 * frame is left alone; a match is consumed, done or not.
	 */
	grid = params->af_grid &&
	       params->af_grid_seq == rkisp2->isp.frame_sequence;
	if (grid)
		params->af_grid = false;
	grid = grid && stats->rawaf_grid;

	block = rkisp2_init_stats_block(rkisp2, pbuf, RKISP2_STATS_BLOCK_RAWAF);
	if (IS_ERR(block))
		return;
	block->af.done = 0;

	done = RKISP2_STATS_MEAS_DONE;
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++) {
		ctrl[core] = rkisp2_read_core(rkisp2, core, ISP3X_RAWAF_CTRL);
		done &= ctrl[core];
	}
	if (!done)
		return;

	t0 = ktime_get_ns();
	rkisp2_stats_af_read(rkisp2, &block->af, grid);
	rkisp2_isr_time_add(RKISP2_ISR_TIME_AF, ktime_get_ns() - t0);

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++)
		rkisp2_write_core(rkisp2, core, ISP3X_RAWAF_CTRL, ctrl[core]);
}

/*
 * Dehaze, while a DHAZ params block has the module on: the registers vendor
 * rkisp_stats_get_dhaz_stats() reads at every frame end when DHAZ_CTRL has
 * the enable set (no done bit, no 3A interrupt bit). One core is copied; in
 * unite mode the two cores are merged with rkaiq's rule (see struct
 * rkisp2_stats_dhaz).
 */
static void rkisp2_stats_dhaz_read(struct rkisp2_device *rkisp2,
				   struct rkisp2_stats_dhaz *dhaz)
{
	u16 iir[2][RKISP2_DHAZ_HIST_IIR_NUM];
	u32 sumh[2], rd0[2], rd1[2], val;
	unsigned int i, core, cores = rkisp2_num_cores(rkisp2);
	u64 wsum;

	for (core = 0; core < cores; core++) {
		sumh[core] = rkisp2_read_core(rkisp2, core, ISP3X_DHAZ_SUMH_RD);
		rd0[core] = rkisp2_read_core(rkisp2, core, ISP3X_DHAZ_ADP_RD0);
		rd1[core] = rkisp2_read_core(rkisp2, core, ISP3X_DHAZ_ADP_RD1);
		for (i = 0; i < RKISP2_DHAZ_HIST_IIR_NUM / 2; i++) {
			val = rkisp2_read_core(rkisp2, core,
					       ISP3X_DHAZ_HIST_REG0 + 4 * i);
			iir[core][2 * i] = val & 0xffff;
			iir[core][2 * i + 1] = val >> 16;
		}
	}

	if (cores == 1) {
		dhaz->pic_sumh = sumh[0];
		dhaz->adp_air_base = rd0[0] >> 16;
		dhaz->adp_wt = rd0[0] & 0xffff;
		dhaz->adp_gratio = rd1[0] >> 16;
		dhaz->adp_tmax = rd1[0] & 0xffff;
		memcpy(dhaz->h_rgb_iir, iir[0], sizeof(dhaz->h_rgb_iir));
	} else {
		wsum = (u64)sumh[0] + sumh[1];
		dhaz->pic_sumh = min_t(u64, wsum, U32_MAX);
		dhaz->adp_air_base = ((rd0[0] >> 16) + (rd0[1] >> 16)) / 2;
		dhaz->adp_wt = ((rd0[0] & 0xffff) + (rd0[1] & 0xffff)) / 2;
		dhaz->adp_gratio = ((rd1[0] >> 16) + (rd1[1] >> 16)) / 2;
		dhaz->adp_tmax = ((rd1[0] & 0xffff) + (rd1[1] & 0xffff)) / 2;
		for (i = 0; i < RKISP2_DHAZ_HIST_IIR_NUM; i++) {
			u64 v;

			if (wsum)
				v = div64_u64((u64)iir[0][i] * sumh[0] +
					      (u64)iir[1][i] * sumh[1], wsum);
			else
				v = ((u32)iir[0][i] + iir[1][i]) / 2;
			dhaz->h_rgb_iir[i] = min_t(u64, v, 1023);
		}
	}
	dhaz->done = 1;
}

static void rkisp2_stats_get_dhaz(struct rkisp2_stats *stats,
				  struct v4l2_isp_buffer *pbuf)
{
	struct rkisp2_device *rkisp2 = stats->rkisp2;
	union rkisp2_stats_block *block;
	unsigned int core;

	if (!(rkisp2->params.meas_stats & RKISP2_MEAS_DHAZ))
		return;

	block = rkisp2_init_stats_block(rkisp2, pbuf, RKISP2_STATS_BLOCK_DHAZ);
	if (IS_ERR(block))
		return;
	/* The vb2 buffer is reused: never leave an older frame's values. */
	memset((u8 *)&block->dhaz + sizeof(block->dhaz.header), 0,
	       sizeof(block->dhaz) - sizeof(block->dhaz.header));

	for (core = 0; core < rkisp2_num_cores(rkisp2); core++)
		if (!(rkisp2_read_core(rkisp2, core, ISP3X_DHAZ_CTRL) &
		      ISP3X_DHAZ_ENMUX))
			return;

	rkisp2_stats_dhaz_read(rkisp2, &block->dhaz);
}

/*
 * BLS measured values, as vendor rkisp_stats_get_bls_stats(): read the four
 * measured registers and name them by color from the sink Bayer pattern.
 * Only valid while the BLS block runs in measured mode.
 */
static void rkisp2_stats_get_bls(struct rkisp2_stats *stats,
				 struct v4l2_isp_buffer *pbuf)
{
	static const unsigned int meas_regs[4] = {
		ISP3X_BLS_A_MEASURED, ISP3X_BLS_B_MEASURED,
		ISP3X_BLS_C_MEASURED, ISP3X_BLS_D_MEASURED,
	};
	/* Position (A=0 .. D=3) of the R, Gr, Gb and B pixels. */
	static const u8 color_pos[][4] = {
		[RKISP2_RAW_RGGB] = { 0, 1, 2, 3 },
		[RKISP2_RAW_GRBG] = { 1, 0, 3, 2 },
		[RKISP2_RAW_GBRG] = { 2, 3, 0, 1 },
		[RKISP2_RAW_BGGR] = { 3, 2, 1, 0 },
	};
	struct rkisp2_device *rkisp2 = stats->rkisp2;
	union rkisp2_stats_block *block;
	struct rkisp2_stats_bls *bls;
	u32 meas[4] = { };
	const u8 *pos;
	unsigned int i, core;
	u32 ctrl;

	block = rkisp2_init_stats_block(rkisp2, pbuf, RKISP2_STATS_BLOCK_BLS);
	if (IS_ERR(block))
		return;

	bls = &block->bls;

	ctrl = rkisp2_read(rkisp2, ISP3X_BLS_CTRL);
	if ((ctrl & (ISP_BLS_ENA | ISP_BLS_MODE_MEASURED)) !=
	    (ISP_BLS_ENA | ISP_BLS_MODE_MEASURED))
		return;

	/* Each core measured its half of the windows: take the mean. */
	for (core = 0; core < rkisp2_num_cores(rkisp2); core++)
		for (i = 0; i < ARRAY_SIZE(meas); i++)
			meas[i] += rkisp2_read_core(rkisp2, core,
						    meas_regs[i]) & 0xffff;
	for (i = 0; i < ARRAY_SIZE(meas); i++)
		meas[i] /= rkisp2_num_cores(rkisp2);

	if (rkisp2->params.raw_type < ARRAY_SIZE(color_pos))
		pos = color_pos[rkisp2->params.raw_type];
	else
		pos = color_pos[RKISP2_RAW_RGGB];

	bls->meas_r = meas[pos[0]];
	bls->meas_gr = meas[pos[1]];
	bls->meas_gb = meas[pos[2]];
	bls->meas_b = meas[pos[3]];
	bls->done = 1;
}

/* This is always called in an intterupt context */
static struct rkisp2_buffer *rkisp2_stats_get_buf(struct rkisp2_stats *stats)
{
	struct rkisp2_buffer *ret = NULL;

	if (stats->cur_buf != NULL)
		return stats->cur_buf;

	/* get one empty buffer */
	if (!list_empty(&stats->stat)) {
		ret = list_first_entry(&stats->stat, struct rkisp2_buffer, queue);
		list_del(&ret->queue);
	}

	stats->cur_buf = ret;

	return ret;
}

static void rkisp2_stats_complete_buf(struct rkisp2_stats *stats, struct rkisp2_buffer *buf)
{
	unsigned int frame_sequence = stats->rkisp2->isp.frame_sequence;
	u64 timestamp = ktime_get_ns();

	vb2_set_plane_payload(&buf->vb.vb2_buf, 0,
			      v4l2_isp_buffer_size(RKISP2_STATS_MAX_SIZE));
	buf->vb.sequence = frame_sequence;
	buf->vb.vb2_buf.timestamp = timestamp;
	vb2_buffer_done(&buf->vb.vb2_buf, VB2_BUF_STATE_DONE);

	stats->cur_buf = NULL;
}

static void rkisp2_stats_send_measurement_3a(struct rkisp2_stats *stats, u32 status)
{
	struct v4l2_isp_buffer *cur_stat_buf;
	struct rkisp2_buffer *cur_buf;

	cur_buf = rkisp2_stats_get_buf(stats);
	if (!cur_buf)
		return;

	cur_stat_buf = (struct v4l2_isp_buffer *)
			vb2_plane_vaddr(&cur_buf->vb.vb2_buf, 0);

	v4l2_isp_stats_init_buffer(cur_stat_buf, V4L2_ISP_VERSION_V1);

	rkisp2_stats_get_rawae_lite(stats, status, cur_stat_buf);

	rkisp2_stats_get_hist(stats, status, cur_stat_buf);

	rkisp2_stats_get_rawawb(stats, status, cur_stat_buf);

	rkisp2_stats_get_ae_big(stats, status, cur_stat_buf);

	rkisp2_stats_get_af(stats, cur_stat_buf);

	rkisp2_stats_get_bls(stats, cur_stat_buf);

	rkisp2_stats_get_dhaz(stats, cur_stat_buf);

	rkisp2_stats_complete_buf(stats, cur_buf);
}

/*
 * Frame end: read the 3A engines that finished, as vendor does
 * (rkisp_stats_isr_v3x() samples ISP_3A_RIS at FRAME, isp_stats_v3x.c:1097).
 * No 3A done bit is unmasked in ISP_ISP3A_IMSC, so the raw status is
 * sampled and limited to the engines a params block enabled
 * (params.meas_3a), which is what ISP_ISP3A_MIS used to give. The bits
 * read are cleared on every core, with or without a free stats buffer, so
 * nothing stays latched; a done bit that comes after the read stays set for
 * the next frame end, as before.
 */
irqreturn_t rkisp2_stats_isr_eof(struct rkisp2_stats *stats)
{
	struct rkisp2_device *rkisp2 = stats->rkisp2;
	unsigned int core, last = rkisp2_num_cores(rkisp2) - 1;
	u32 ris[2], status;
	u64 t0 = ktime_get_ns();

	for (core = 0; core <= last; core++)
		ris[core] = rkisp2_read_core(rkisp2, core, ISP_ISP3A_RIS);
	/* In unite mode the right core finishes last: work from its status. */
	status = ris[last] & rkisp2->params.meas_3a;

	spin_lock(&stats->lock);
	rkisp2_stats_send_measurement_3a(stats, status);
	spin_unlock(&stats->lock);

	for (core = 0; core <= last; core++)
		if (ris[core])
			rkisp2_write_core(rkisp2, core, ISP_ISP3A_ICR,
					  ris[core]);

	rkisp2_isr_time_add(RKISP2_ISR_TIME_EOF, ktime_get_ns() - t0);
	return IRQ_HANDLED;
}

static void rkisp2_init_stats(struct rkisp2_stats *stats)
{
	stats->vdev_fmt.fmt.meta.dataformat =
		V4L2_META_FMT_RKISP2_STATS;
	stats->vdev_fmt.fmt.meta.buffersize =
		v4l2_isp_buffer_size(RKISP2_STATS_MAX_SIZE);
}

int rkisp2_stats_register(struct rkisp2_device *rkisp2)
{
	struct rkisp2_stats *stats = &rkisp2->stats;
	struct rkisp2_vdev_node *node = &stats->vnode;
	struct video_device *vdev = &node->vdev;
	int ret;

	stats->rkisp2 = rkisp2;
	mutex_init(&node->vlock);
	INIT_LIST_HEAD(&stats->stat);
	spin_lock_init(&stats->lock);

	strscpy(vdev->name, RKISP2_STATS_DEV_NAME, sizeof(vdev->name));

	video_set_drvdata(vdev, stats);
	vdev->ioctl_ops = &rkisp2_stats_ioctl;
	vdev->fops = &rkisp2_stats_fops;
	vdev->release = video_device_release_empty;
	vdev->lock = &node->vlock;
	vdev->v4l2_dev = &rkisp2->v4l2_dev;
	vdev->queue = &node->buf_queue;
	vdev->device_caps = V4L2_CAP_META_CAPTURE | V4L2_CAP_STREAMING;
	vdev->vfl_dir =  VFL_DIR_RX;
	rkisp2_stats_init_vb2_queue(vdev->queue, stats);
	rkisp2_init_stats(stats);
	video_set_drvdata(vdev, stats);

	node->pad.flags = MEDIA_PAD_FL_SINK;
	ret = media_entity_pads_init(&vdev->entity, 1, &node->pad);
	if (ret)
		goto error;

	ret = video_register_device(vdev, VFL_TYPE_VIDEO, -1);
	if (ret) {
		dev_err(&vdev->dev,
			"failed to register %s, ret=%d\n", vdev->name, ret);
		goto error;
	}

	return 0;

error:
	media_entity_cleanup(&vdev->entity);
	mutex_destroy(&node->vlock);
	stats->rkisp2 = NULL;
	return ret;
}

void rkisp2_stats_unregister(struct rkisp2_device *rkisp2)
{
	struct rkisp2_stats *stats = &rkisp2->stats;
	struct rkisp2_vdev_node *node = &stats->vnode;
	struct video_device *vdev = &node->vdev;

	if (!stats->rkisp2)
		return;

	vb2_video_unregister_device(vdev);
	media_entity_cleanup(&vdev->entity);
	mutex_destroy(&node->vlock);
}
