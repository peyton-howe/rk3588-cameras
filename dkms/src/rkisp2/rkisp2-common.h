/* SPDX-License-Identifier: (GPL-2.0-or-later OR MIT) */
/*
 * Rockchip ISP2 Driver - Common definitions
 *
 * Copyright (C) 2019 Collabora, Ltd.
 * Copyright (C) 2026 Ideas on Board Oy.
 *
 * Based on Rockchip ISP2 driver by Rockchip Electronics Co., Ltd.
 * Copyright (C) 2017 Rockchip Electronics Co., Ltd.
 */

#ifndef _RKISP2_COMMON_H
#define _RKISP2_COMMON_H

#include <linux/clk.h>
#include <linux/interrupt.h>
#include <linux/list.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>
#include <linux/media/rockchip/rkisp2-config.h>
#include <media/media-device.h>
#include <media/media-entity.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-isp.h>
#include <media/videobuf2-v4l2.h>
#include "rkisp2-v4l2-compat.h"

#include "rkisp2-regs.h"

struct dentry;
struct regmap;

/*
 * flags on the 'direction' field in struct rkisp2_mbus_info' that indicate
 * on which pad the media bus format is supported
 */
#define RKISP2_ISP_SD_SRC			BIT(0)
#define RKISP2_ISP_SD_SINK			BIT(1)

/*
 * Minimum values for the width and height of entities. The maximum values are
 * model-specific and stored in the rkisp2_info structure.
 */
#define RKISP2_ISP_MIN_WIDTH			32
#define RKISP2_ISP_MIN_HEIGHT			32

#define RKISP2_RSZ_MP_SRC_MAX_WIDTH		4672
#define RKISP2_RSZ_MP_SRC_MAX_HEIGHT		3504
#define RKISP2_RSZ_SP_SRC_MAX_WIDTH		1920
#define RKISP2_RSZ_SP_SRC_MAX_HEIGHT		1920
#define RKISP2_RSZ_SRC_MIN_WIDTH		32
#define RKISP2_RSZ_SRC_MIN_HEIGHT		16

/* the default width and height of all the entities */
#define RKISP2_DEFAULT_WIDTH			800
#define RKISP2_DEFAULT_HEIGHT			600

#define RKISP2_DRIVER_NAME			"rkisp2"
#define RKISP2_BUS_INFO				"platform:" RKISP2_DRIVER_NAME

/* maximum number of clocks (unite lists both ISP cores) */
#define RKISP2_MAX_BUS_CLK			16

/* IRQ lines */
enum rkisp2_irq_line {
	RKISP2_IRQ_ISP = 0,
	RKISP2_IRQ_MI,
	RKISP2_IRQ_MIPI,
	RKISP2_NUM_IRQS,
};

/* enum for the resizer pads */
/* enum for the csi receiver pads */
/* enum for the capture id */
enum rkisp2_stream_id {
	RKISP2_MAINPATH,
	RKISP2_SELFPATH,
	RKISP2_MAINPATH_FBC = 31,
};

/* bayer patterns */
enum rkisp2_fmt_raw_pat_type {
	RKISP2_RAW_RGGB = 0,
	RKISP2_RAW_GRBG,
	RKISP2_RAW_GBRG,
	RKISP2_RAW_BGGR,
};

/* This needs to match the sink video pads below */
enum rkisp2_rawrd_id {
	RKISP2_RAWRD0,
	RKISP2_RAWRD1,
	RKISP2_RAWRD2,
	RKISP2_RAWRD_MAX,
};

/* enum for the isp pads */
enum rkisp2_isp_pad {
	RKISP2_ISP_PAD_SINK_VIDEO_DMA_BASE,
	RKISP2_ISP_PAD_SINK_VIDEO_DMA_0 = RKISP2_ISP_PAD_SINK_VIDEO_DMA_BASE,
	RKISP2_ISP_PAD_SINK_VIDEO_DMA_1,
	RKISP2_ISP_PAD_SINK_VIDEO_DMA_2,
	RKISP2_ISP_PAD_SINK_VIDEO_DMA_MAX,
	RKISP2_ISP_PAD_SINK_VIDEO_CIF = RKISP2_ISP_PAD_SINK_VIDEO_DMA_MAX,
	RKISP2_ISP_PAD_SINK_PARAMS,
	RKISP2_ISP_PAD_SOURCE_VIDEO_MAIN,
	RKISP2_ISP_PAD_SOURCE_VIDEO_SELF,
	RKISP2_ISP_PAD_SOURCE_STATS,
	RKISP2_ISP_PAD_MAX
};

/*
 * enum rkisp2_feature - ISP features
 *
 * @RKISP2_FEATURE_DUAL_CROP: The ISP has the dual crop block at the resizer input
 *
 * The ISP features are stored in a bitmask in &rkisp2_info.features and allow
 * the driver to implement support for features present in some ISP versions
 * only.
 */
enum rkisp2_feature {
	RKISP2_FEATURE_DUAL_CROP = BIT(0),
};

#define rkisp2_has_feature(rkisp2, feature) \
	((rkisp2)->info->features & RKISP2_FEATURE_##feature)

/*
 * struct rkisp2_info - Model-specific ISP Information
 *
 * @clks: array of ISP clock names
 * @clk_size: number of entries in the @clks array
 * @isrs: array of ISP interrupt descriptors
 * @isr_size: number of entries in the @isrs array
 * @isp_ver: ISP version
 * @features: bitmask of rkisp2_feature features implemented by the ISP
 * @max_width: maximum input frame width
 * @max_height: maximum input frame height
 * @unite: device owns both ISP register windows
 *
 * This structure contains information about the ISP specific to a particular
 * ISP model, version, or integration in a particular SoC.
 */
struct rkisp2_info {
	const char * const *clks;
	unsigned int clk_size;
	const struct rkisp2_isr_data *isrs;
	unsigned int isr_size;
	enum rkisp2_isp_version isp_ver;
	unsigned int features;
	unsigned int max_width;
	unsigned int max_height;
	bool unite;
};

/*
 * struct rkisp2_isp - ISP subdev entity
 *
 * @sd:				v4l2_subdev variable
 * @rkisp2:			pointer to rkisp2_device
 * @pads:			media pads
 * @sink_fmt:			input format
 * @frame_sequence:		used to synchronize frame_id between video devices.
 * @dphy_errctrl_disabled:	flag to re-enable DPHY errctrl interrupt after error
 * @ctrls:			read-only capability controls (RKISP2_CID_*)
 */
struct rkisp2_isp {
	struct v4l2_subdev sd;
	struct rkisp2_device *rkisp2;
	struct media_pad pads[RKISP2_ISP_PAD_MAX];
	struct v4l2_ctrl_handler ctrls;
	const struct rkisp2_mbus_info *sink_fmt;
	__u32 frame_sequence;
	bool dphy_errctrl_disabled;
};

/*
 * struct rkisp2_vdev_node - Container for the video nodes: params, stats, mainpath, selfpath
 *
 * @buf_queue:	queue of buffers
 * @vlock:	lock of the video node
 * @vdev:	video node
 * @pad:	media pad
 */
struct rkisp2_vdev_node {
	struct vb2_queue buf_queue;
	struct mutex vlock; /* ioctl serialization mutex */
	struct video_device vdev;
	struct media_pad pad;
};

/*
 * struct rkisp2_buffer - A container for the vb2 buffers used by the video devices:
 *			  stats, mainpath, selfpath
 *
 * @vb:		vb2 buffer
 * @queue:	entry of the buffer in the queue
 * @buff_addr:	dma addresses of each plane, used only by the capture devices: selfpath, mainpath
 */
struct rkisp2_buffer {
	struct vb2_v4l2_buffer vb;
	struct list_head queue;
	dma_addr_t buff_addr[VIDEO_MAX_PLANES];
};

/*
 * struct rkisp2_params_buffer - A container for the vb2 buffers used by the
 *				 params video device
 *
 * @vb:		vb2 buffer
 * @queue:	entry of the buffer in the queue
 * @cfg:	scratch buffer used for caching the ISP configuration parameters
 */
struct rkisp2_params_buffer {
	struct vb2_v4l2_buffer vb;
	struct list_head queue;
	struct v4l2_isp_params_buffer *cfg;
};

static inline struct rkisp2_params_buffer *
to_rkisp2_params_buffer(struct vb2_v4l2_buffer *vbuf)
{
	return container_of(vbuf, struct rkisp2_params_buffer, vb);
}

/*
 * struct rkisp2_dummy_buffer - A buffer to write the next frame to in case
 *				there are no vb2 buffers available.
 *
 * @vaddr:	return value of call to dma_alloc_attrs.
 * @dma_addr:	dma address of the buffer.
 * @size:	size of the buffer.
 */
struct rkisp2_dummy_buffer {
	void *vaddr;
	dma_addr_t dma_addr;
	u32 size;
};

struct rkisp2_device;

struct rkisp2_dmarx_fmt {
	u32 fourcc;
	u8 bpp;
};

struct rkisp2_rawrd_cfg {
	const char *name;
	u32 base_reg;
	u32 length_reg;
	u32 enable_mask;
	u8 channel_sel;
};

struct rkisp2_dmarx_chan {
	struct rkisp2_device *rkisp2;
	struct rkisp2_vdev_node vnode;
	spinlock_t buf_lock;
	struct list_head buf_queue;
	unsigned int queued;	/* buffers in buf_queue */
	struct rkisp2_buffer *curr_buf;
	const struct rkisp2_dmarx_fmt *fmts;
	unsigned int fmt_cnt;
	const struct rkisp2_dmarx_fmt *fmt;
	struct v4l2_pix_format_mplane pix;
	const struct rkisp2_rawrd_cfg *cfg;
	enum rkisp2_rawrd_id id;
	bool streaming;
};

/* The ISP FRAME bit of struct rkisp2_dmarx ends (MI frame ends use 0-1) */
#define RKISP2_RDBK_ISP_FRAME	BIT(31)

/*
 * struct rkisp2_dmarx - ISP memory read (readback) channels
 *
 * One raw frame is in flight at a time, as in vendor's rkisp_check_idle():
 * a read starts only when the ISP FRAME and every MI frame end of the
 * previous one have been handled.
 *
 * @chan:	the rawrd channels
 * @num_chans:	number of channels
 * @lock:	protects the fields below; taken before a chan->buf_lock
 * @busy:	a read was started and its frame has not ended yet
 * @vstart:	the ISP V_START of the frame in flight was handled
 * @ends:	frame ends of the frame in flight handled so far: the MI frame
 *		end bits (RKISP2_CIF_MI_FRAME()) and RKISP2_RDBK_ISP_FRAME
 * @ends_mask:	the frame ends the frame in flight waits for
 * @stalled:	the watchdog gave up: no read starts until the stream restarts
 *		or the ISP ends a frame again
 * @wd_retried:	the watchdog dropped a frame and started the next read, and
 *		no frame has ended since
 * @kick_jiffies: when the read in flight was started
 * @hdr_x2:	two-exposure readback (module parameter rawrd_hdr_x2, latched
 *		when the first channel starts): every read takes one buffer
 *		from rawrd1 (long, MI_RAW0) and one from rawrd0 (short,
 *		MI_RAW2), vendor HDR_RDBK_FRAME2, and the HDR merge may run
 * @wq:		the watchdog's own ordered workqueue
 * @watchdog:	the readback watchdog (rkisp2_rdbk_watchdog())
 */
struct rkisp2_dmarx {
	struct rkisp2_dmarx_chan chan[RKISP2_RAWRD_MAX];
	unsigned int num_chans;
	spinlock_t lock; /* the readback state */
	bool busy;
	bool vstart;
	u32 ends;
	u32 ends_mask;
	bool stalled;
	bool wd_retried;
	unsigned long kick_jiffies;
	bool hdr_x2;
	struct workqueue_struct *wq;
	struct delayed_work watchdog;
	/* woken when the frame in flight retires (rkisp2_rdbk_retire()) */
	wait_queue_head_t idle;
};

/*
 * struct rkisp2_capture - ISP capture video device
 *
 * @vnode:	  video node
 * @rkisp2:	  pointer to rkisp2_device
 * @id:		  id of the capture, one of RKISP2_SELFPATH, RKISP2_MAINPATH
 * @ops:	  list of callbacks to configure the capture device.
 * @config:	  a pointer to the list of registers to configure the capture format.
 * @is_streaming: device is streaming
 * @is_stopping:  stop_streaming callback was called and the device is in the process of
 *		  stopping the streaming.
 * @done:	  when stop_streaming callback is called, the device waits for the next irq
 *		  handler to stop the streaming by waiting on the 'done' wait queue.
 *		  If the irq handler is not called, the stream is stopped by the callback
 *		  after timeout.
 * @stride:       the line stride for the first plane, in pixel units
 * @buf.lock:	  lock to protect buf.queue
 * @buf.queue:	  queued buffer list
 * @buf.dummy:	  dummy space to store dropped data
 *
 * rkisp2 uses shadow registers, so it needs two buffers at a time
 * @buf.curr:	  the buffer used for current frame
 * @buf.next:	  the buffer used for next frame
 * @pix.cfg:	  pixel configuration
 * @pix.info:	  a pointer to the v4l2_format_info of the pixel format
 * @pix.fmt:	  buffer format
 */
struct rkisp2_capture {
	struct rkisp2_vdev_node vnode;
	struct rkisp2_device *rkisp2;
	enum rkisp2_stream_id id;
	const struct rkisp2_capture_ops *ops;
	const struct rkisp2_capture_config *config;
	bool is_streaming;
	bool is_stopping;
	wait_queue_head_t done;
	unsigned int stride;
	struct {
		/* protects queue, curr and next */
		spinlock_t lock;
		struct list_head queue;
		struct rkisp2_dummy_buffer dummy;
		struct rkisp2_buffer *curr;
		struct rkisp2_buffer *next;
	} buf;
	struct {
		const struct rkisp2_capture_fmt_cfg *cfg;
		const struct v4l2_format_info *info;
		struct v4l2_pix_format_mplane fmt;
	} pix;
};

/*
 * struct rkisp2_stats - ISP Statistics device
 *
 * @vnode:	  video node
 * @rkisp2:	  pointer to the rkisp2 device
 * @lock:	  locks the buffer list 'stat'
 * @stat:	  queue of rkisp2_buffer
 * @vdev_fmt:	  v4l2_format of the metadata format
 * @cur_buf:	  the current buffer to accumulate stats over multiple interrupts
 *
 * The stats are handled at end-of-frame as opposed to on the stats3a
 * interrupts as there is one interrupt per stats block that has completed, and
 * as we don't yet support returning partial stats to userspace, it's not
 * really worth accumulating them separately. Thus we can simply accumulate
 * whichever stats blocks have completed by checking their respective done bits
 * (except ae_lite, whose bit is never set) at end-of-frame time. As in vendor,
 * the 3A done interrupts stay masked: the frame end samples ISP_ISP3A_RIS
 * and clears what it read (rkisp2_stats_isr_eof()).
 *
 * A note on the per-block stats3a interrupts: There seem to be separate
 * interrupts in stats 3a for big modules and non-big modules. The conditions
 * that cause separate interrupts are not yet fully understood, but is
 * hypothesized to be big-mode & different window size compared to lite mode.
 * The core stats (in the main ISP register space, similar to the rkisp1) are
 * hypothesized to not exist.
 */
struct rkisp2_stats {
	struct rkisp2_vdev_node vnode;
	struct rkisp2_device *rkisp2;

	spinlock_t lock; /* locks the buffers list 'stats' */
	struct list_head stat;
	struct v4l2_format vdev_fmt;

	struct rkisp2_buffer *cur_buf;

	unsigned int awb_window_offset;
	/* rawaf_grid module param, latched at stream on: N reads no grid. */
	bool rawaf_grid;
};

/* A 3D LUT table buffer (see rkisp2_params_3dlut()). */
struct rkisp2_params_lut3d_buf {
	void *vaddr;
	dma_addr_t dma;
};

/* Two buffers so a new table is never written while the ISP reads one. */
#define RKISP2_PARAMS_LUT3D_BUFS	2
/* One 32-bit word per grid point (vendor ISP3X_3DLUT_BUF_SIZE). */
#define RKISP2_PARAMS_LUT3D_SIZE	(9 * 9 * 9 * 4)

/*
 * A CAC or LDCH mesh: two DMA buffers per core, each as big as the uAPI cap
 * (RKISP2_CAC_MESH_MAX / RKISP2_LDCH_MESH_MAX words), allocated with the
 * device at registration and freed with it, so no buffer the hardware may
 * still read is ever freed while the device exists (see
 * rkisp2_params_mesh_alloc()).
 *
 * @buf:	[core][n]; vaddr NULL when allocation failed (the block is then
 *		rejected at QBUF)
 * @size:	bytes in each buffer
 * @cur:	the buffer the hardware was last pointed at
 * @seq:	rkisp2_params.apply_seq of that programming
 * @live:	the module is on with buf[*][cur] programmed in this stream; an
 *		unchanged mesh then leaves MI_LUT_*_RD_* alone (the LUT engine
 *		may be pre-reading from them at the frame end)
 * @ctrl:	CAC: the CAC_CTRL control bits written with that programming
 */
struct rkisp2_params_mesh {
	struct rkisp2_dummy_buffer buf[2][2];
	u32 size;
	unsigned int cur;
	u32 seq;
	bool live;
	u32 ctrl;
};

/*
 * Bayer 3DNR state, changed only under rkisp2_bay3d.lock in process context.
 * IDLE: no stream. OFF: a stream with a non-Bayer input, no 3DNR.
 * DORMANT: a Bayer stream without buffers; the first enabled BAY3D block at
 * QBUF allocates them (buf_prepare) and arms. ARMED: the buffers exist for
 * this stream's sink; freed at stream stop. The interrupt path reads it with
 * smp_load_acquire() and uses the buffers only when ARMED.
 */
enum rkisp2_bay3d_state {
	RKISP2_BAY3D_IDLE,
	RKISP2_BAY3D_OFF,
	RKISP2_BAY3D_DORMANT,
	RKISP2_BAY3D_ARMED,
};

/*
 * struct rkisp2_bay3d - Bayer 3DNR DMA buffers, one set per core
 *
 * @iir:	previous-frame IIR buffer (read and write base)
 * @cur:	current-frame buffer (read and write base)
 * @ds:		downscaled buffer (read and write base)
 * @iir_size:	bytes of each @iir and @cur buffer (MI_BAY3D_*_WR_SIZE)
 * @ds_size:	bytes of each @ds buffer
 * @width:	the ISP sink width of the running stream
 * @height:	the ISP sink height of the running stream
 * @lock:	serializes arming (buf_prepare) against stream start and stop
 * @state:	enum rkisp2_bay3d_state
 */
struct rkisp2_bay3d {
	struct rkisp2_dummy_buffer iir[2];
	struct rkisp2_dummy_buffer cur[2];
	struct rkisp2_dummy_buffer ds[2];
	u32 iir_size;
	u32 ds_size;
	u32 width;
	u32 height;
	struct mutex lock; /* arming vs stream start/stop (process context) */
	enum rkisp2_bay3d_state state;
};

/*
 * Measurement engines whose stats block is in the stats buffer
 * (struct rkisp2_params.meas_stats). A Phase 3 params block sets its bit
 * when it enables the engine and clears it on disable; the stats ISR emits
 * the block only while the bit is set, so a client that never sends these
 * blocks gets the same stats buffer as before.
 */
#define RKISP2_MEAS_RAWAWB		BIT(0)
#define RKISP2_MEAS_RAWAE1		BIT(1)
#define RKISP2_MEAS_RAWAE2		BIT(2)
#define RKISP2_MEAS_RAWAE3		BIT(3)
#define RKISP2_MEAS_RAWAF		BIT(4)
#define RKISP2_MEAS_DHAZ		BIT(5)	/* phase 4: dehaze stats */

#define RKISP2_LDCH_TRACE_LEN		8

/*
 * struct rkisp2_cac_trace - CAC stall trace (debugfs regs/ldch "cac_trace").
 * Recorded only while a CAC block has the module on in this stream
 * (rkisp2_params_mesh.live), so a stream without CAC reads and writes no
 * extra register. Reset at stream start. The first RKISP2_CAC_TRACE_LEN - 1
 * events of the stream are kept (the readback stall comes on frame 1 or 2);
 * the last slot holds the latest readback watchdog.
 *
 * @n:		events recorded in this stream (watchdogs included)
 * @cfg_upd:	forced shadow updates (ISP_CFG_UPD) in this stream, all modules
 * @ev:		@frame frame_sequence; @what RKISP2_CAC_EV_* kind in bits 7:0,
 *		RKISP2_CAC_EV_* flags above; @a, @b, @c, @d per kind:
 *		BLOCK: CAC_CTRL before, after, ISP_CTRL1, MI_LUT_CAC_RD_BASE;
 *		FRAME_END: CAC_CTRL before the params, after, ISP_CTRL1, FLAGS_SHD;
 *		WATCHDOG: CAC_CTRL, ISP_RIS, MI_RIS, MI_STATUS
 */
#define RKISP2_CAC_TRACE_LEN		16
#define RKISP2_CAC_EV_BLOCK		1
#define RKISP2_CAC_EV_FRAME_END		2
#define RKISP2_CAC_EV_WATCHDOG		3
#define RKISP2_CAC_EV_APPLIED		BIT(8)	/* a params buffer was applied */
#define RKISP2_CAC_EV_FORCED		BIT(9)	/* with a forced ISP_CFG_UPD */
#define RKISP2_CAC_EV_SAME		BIT(10)	/* BLOCK: mesh unchanged, reused */
#define RKISP2_CAC_EV_IDLE		BIT(11)	/* FRAME_END: readback idle point */
struct rkisp2_cac_trace {
	u32 n;
	u32 cfg_upd;
	struct {
		u32 frame;
		u32 what;
		u32 a, b, c, d;
	} ev[RKISP2_CAC_TRACE_LEN];
};

/*
 * struct rkisp2_ldch_exp - LDCH experiment state (module parameter ldch_mode,
 * see rkisp2-params.c and README.md). Set at stream start; only used with
 * ldch_experimental=1 on a single ISP. Shown in debugfs regs/ldch.
 *
 * @mode:	ldch_mode latched at stream start (0 without ldch_experimental)
 * @flags:	RKISP2_LDCH_F_* of @mode
 * @arm:	two-step enable: the mesh is programmed with LDCH off, the
 *		next params application sets the enable
 * @small:	clear the ISP_CTRL1 big mode bits (vendor's size rule)
 * @seq:	apply_seq of the last application that changed LDCH
 * @forced:	forced shadow updates issued while LDCH was on or changing
 * @latched:	params applications left to the frame-boundary latch
 * @map_err:	frame-end interrupts that saw LDCH_STS MAP_ERR (bit 29)
 * @map_err_frame: frame sequence of the first of them
 * @map_clr:	MAP_ERR write-backs at frame end (ldch_mode flag CLR_ERR)
 * @trace_n:	LDCH_STS samples taken (the last RKISP2_LDCH_TRACE_LEN kept)
 * @trace:	frame sequence and LDCH_STS read at a frame end interrupt
 *		while LDCH was on or armed
 */
struct rkisp2_ldch_exp {
	u32 mode;
	u32 flags;
	bool arm;
	bool small;
	u32 seq;
	u32 forced;
	u32 latched;
	u32 map_err;
	u32 map_err_frame;
	u32 map_clr;
	u32 trace_n;
	struct {
		u32 frame;
		u32 sts;
	} trace[RKISP2_LDCH_TRACE_LEN];
};

/*
 * struct rkisp2_lut_prime - mesh pre-read priming (module parameter
 * lut_prime, rkisp2_params_lut_prime()), debugfs regs/ldch "lut_prime".
 * Reset at stream start.
 *
 * @n:		primes issued (CAC or LDCH enabled, or a new mesh)
 * @fetched:	of them, ISP_RIS FETCH_LUT_END (bit 30) came within the wait
 * @extra:	of them, the application had left its update to the latch,
 *		so the prime forced that one too
 * @frame:	frame sequence of the last prime
 * @us:		microseconds the last prime waited for FETCH_LUT_END
 * @cac:	CAC_CTRL after the last prime's wait
 * @ldch:	LDCH_STS after the last prime's wait
 */
struct rkisp2_lut_prime {
	u32 n;
	u32 fetched;
	u32 extra;
	u32 frame;
	u32 us;
	u32 cac;
	u32 ldch;
};

/*
 * struct rkisp2_params - ISP input parameters device
 *
 * @vnode:			video node
 * @rkisp2:			pointer to the rkisp2 device
 * @buf_lock:			locks the buffer list 'params'
 * @params:			queue of rkisp2_buffer
 * @raw_type:			the bayer pattern on the isp video sink pad
 * @quantization:		source pad range at stream start, overridable by CGC
 * @lut3d:			3D LUT DMA buffers (NULL vaddr if allocation failed)
 * @lut3d_idx:			the 3D LUT buffer the next 3DLUT block fills
 * @meas_stats:			RKISP2_MEAS_* engines a params block enabled,
 *				read by the stats ISR (which runs before the
 *				next frame's params are applied); cleared at
 *				stream start
 * @meas_3a:			ISP_ISP3A_RIS done bits of the 3A engines a
 *				params block enabled. The stats ISR samples
 *				ISP_ISP3A_RIS at frame end and reads only these
 *				engines. The bits are never unmasked in
 *				ISP_ISP3A_IMSC (vendor does not, for Bayer
 *				output); cleared at stream start
 * @afaemode:			the RAWAF block has AF-AE mode on: RAWAE_BIG1 is
 *				AF's AE window and RAWAE3 blocks are ignored
 *				(vendor afaemode_en); cleared at stream start
 * @apply_seq:			incremented once per rkisp2_params_configure()
 * @rdbk_latch:			the application in progress is at the readback
 *				idle point and leaves the shadow update to the
 *				next frame start (rkisp2_params_isr())
 * @rdbk_latched:		applications left to the frame-start latch
 * @cac:			CAC mesh buffers
 * @cac_trace:			CAC stall trace (struct rkisp2_cac_trace)
 * @ldch:			LDCH mesh buffers
 * @ldch_exp:			LDCH experiment mode state (ldch_mode)
 * @bay3d:			Bayer 3DNR buffers and their state
 */
struct rkisp2_params {
	struct rkisp2_vdev_node vnode;
	struct rkisp2_device *rkisp2;

	spinlock_t buf_lock; /* locks the buffers list 'params' */
	struct list_head params;

	enum rkisp2_fmt_raw_pat_type raw_type;

	/*
	 * Seeded from the source pad at stream start, then set by the CGC
	 * block. CPROC and image effects read it.
	 */
	enum v4l2_quantization quantization;

	struct rkisp2_params_lut3d_buf lut3d[RKISP2_PARAMS_LUT3D_BUFS];
	unsigned int lut3d_idx;
	u32 meas_stats;
	u32 meas_3a;
	bool afaemode;
	/*
	 * A RAWAF block with RKISP2_PARAMS_FL_AF_GRID asked for the grid of
	 * frame @af_grid_seq (the frame its params buffer applies to). The
	 * frame end of that frame reads it (rkisp2_stats_get_af()).
	 */
	bool af_grid;
	u32 af_grid_seq;
	/*
	 * LDCH is enabled. LDCH_STS bit 0 itself is cleared again after every
	 * forced shadow update (rkisp2_params_cfg_upd()), so this is the
	 * driver's record of the enable.
	 */
	bool ldch_on;
	struct rkisp2_ldch_exp ldch_exp;

	/*
	 * HDR merge: the HDRMGE_CTRL value the driver last wrote (the register
	 * can read back hardware status bits that are never written back),
	 * whether the merge is running (module and gain bit on), whether the
	 * last HDRMGE block enabled it (hdrmge_want), and whether the "left
	 * disabled" message was logged in this stream.
	 */
	u32 hdrmge_ctrl;
	bool hdrmge_on;
	bool hdrmge_want;
	bool hdrmge_logged;

	u32 apply_seq;
	bool rdbk_latch;
	unsigned long rdbk_latched;
	struct rkisp2_params_mesh cac;
	struct rkisp2_cac_trace cac_trace;
	struct rkisp2_params_mesh ldch;
	struct rkisp2_bay3d bay3d;
	/*
	 * A handler of this application enabled CAC or LDCH or programmed a
	 * new mesh: rkisp2_params_configure() primes the mesh pre-read.
	 */
	bool lut_prime;
	struct rkisp2_lut_prime prime;
};

/*
 * struct rkisp2_resizer - ISP resizer device
 *
 * This struct stores information relevant to the configuration of the resizer
 * and dual crop blocks. There is no associated subdev because hardware-wise
 * this resides in the ISP block, but we configure it via parameters buffers to
 * enable synchronous crop rectangle configuration. The configuration
 * information is populated at s_stream time and does not change.
 *
 * @rkisp2:			Pointer to the rkisp2 device
 * @id:				id of the capture, one of RKISP2_SELFPATH, RKISP2_MAINPATH
 * @config:			The register set for the resizer and dual crop
 * @sink_size:			The size of the sink format of the ISP subdev sink pad
 * @source_size:		The size of the pad-specific source format of
 *				the ISP subdev sink pad
 * @source_format:		The mbus format of the ISP subdev source pad
 * @source_fmt_info:		A pointer to the v4l2_format_info of the pixel
 *
 *
 * @sink_size is the ISP sink size (corresponding to the output of IS). It will
 * be used to compare the crop rectangle to check if dual crop needs to be
 * enabled or not.
 *
 * @source_size is the output of the combined dual crop + resizer.
 */
struct rkisp2_resizer {
	struct rkisp2_device *rkisp2;
	enum rkisp2_stream_id id;
	const struct rkisp2_resizer_config *config;

	struct v4l2_rect sink_size;
	struct v4l2_rect source_size;

	struct v4l2_mbus_framefmt source_format;
	const struct v4l2_format_info *source_fmt_info;
};

/*
 * struct rkisp2_irq_guard - interrupt storm guard of one line
 *
 * @window_ns:	start of the current counting window (ktime_get_mono_fast_ns())
 * @count:	handler entries in that window
 * @tripped:	the storm was reported and every ISP interrupt masked; the
 *		handler returns IRQ_NONE until the next stream start
 */
struct rkisp2_irq_guard {
	u64 window_ns;
	u32 count;
	bool tripped;
};

struct rkisp2_debug {
	struct dentry *debugfs_dir;
	unsigned long data_loss;
	unsigned long outform_size_error;
	unsigned long img_stabilization_size_error;
	unsigned long inform_size_error;
	unsigned long irq_delay;
	unsigned long mipi_error;
	unsigned long stats_error;
	unsigned long stats3a_irq;
	unsigned long stop_timeout[2];
	unsigned long frame_drop[2];
	unsigned long complete_frames;
	unsigned long rawrd_frameloss;
	unsigned long rawrd_kick_isr;
	unsigned long rawrd_kick_idle;
	unsigned long rawrd_watchdog;
	unsigned long rawrd_stop_timeout;
	unsigned long stats3a_hist_ch0_count;
	unsigned long stats3a_hist_ch1_count;
	unsigned long stats3a_hist_ch2_count;
	unsigned long stats3a_hist_big_count;
	unsigned long stats3a_awb_count;
	unsigned long stats3a_awb_done_count;
};

/*
 * struct rkisp2_device - ISP platform device
 *
 * @base_addr:	   base register address
 * @unite_base:	   second ISP window, when this device is isp-unite
 * @unite_left_isp: frame end flags of the left core's ISP block that were seen
 *		   and cleared but whose frame has not been handled yet
 * @unite_left_mi: same for the left core's MI (output write) block
 * @unite_right_mi: right MI frame ends waiting for the left core to finish
 * @dev:	   a pointer to the struct device
 * @clk_size:	   number of clocks
 * @clks:	   array of clocks
 * @gasket:	   the gasket - i.MX8MP only
 * @gasket_id:	   the gasket ID (0 or 1) - i.MX8MP only
 * @v4l2_dev:	   v4l2_device variable
 * @media_dev:	   media_device variable
 * @notifier:	   a notifier to register on the v4l2-async API to be notified on the sensor
 * @source:        source subdev in-use, set when starting streaming
 * @csi:	   internal CSI-2 receiver
 * @isp:	   ISP sub-device
 * @resizer_devs:  resizer sub-devices
 * @capture_devs:  capture devices
 * @dmarx:	   ISP memory read device
 * @params:	   ISP parameters metadata output device
 * @stats:	   ISP statistics metadata capture device
 * @pipe:	   media pipeline
 * @stream_lock:   serializes {start/stop}_streaming callbacks between the capture devices.
 * @debug:	   debug params to be exposed on debugfs
 * @info:	   version-specific ISP information
 * @irqs:          IRQ line numbers
 * @irqs_enabled:  the hardware is enabled and can cause interrupts
 * @irq_guard:	   interrupt storm guard per line (rkisp2_irq_storm_guard())
 */
struct rkisp2_device {
	void __iomem *base_addr;
	void __iomem *unite_base;
	u32 unite_left_isp;
	u32 unite_left_mi;
	u32 unite_right_mi;
	struct device *dev;
	unsigned int clk_size;
	struct clk_bulk_data clks[RKISP2_MAX_BUS_CLK];
	struct regmap *gasket;
	unsigned int gasket_id;
	struct v4l2_device v4l2_dev;
	struct media_device media_dev;
	struct v4l2_async_notifier notifier;
	struct v4l2_subdev *source;
	struct rkisp2_isp isp;
	struct rkisp2_resizer resizer_devs[2];
	struct rkisp2_capture capture_devs[2];
	struct rkisp2_dmarx dmarx;
	struct rkisp2_params params;
	struct rkisp2_stats stats;
	struct media_pipeline pipe;
	struct mutex stream_lock; /* serialize {start/stop}_streaming cb between capture devices */
	struct rkisp2_debug debug;
	const struct rkisp2_info *info;
	int irqs[RKISP2_NUM_IRQS];
	bool irqs_enabled;
	struct rkisp2_irq_guard irq_guard[RKISP2_NUM_IRQS];
};

/*
 * struct rkisp2_mbus_info - ISP media bus info, Translates media bus code to hardware
 *			     format values
 *
 * @mbus_code: media bus code
 * @pixel_enc: pixel encoding
 * @mipi_dt:   mipi data type
 * @yuv_seq:   the order of the Y, Cb, Cr values
 * @bus_width: bus width
 * @bayer_pat: bayer pattern
 * @direction: a bitmask of the flags indicating on which pad the format is supported on
 */
struct rkisp2_mbus_info {
	u32 mbus_code;
	enum v4l2_pixel_encoding pixel_enc;
	u32 mipi_dt;
	u32 yuv_seq;
	u8 bus_width;
	enum rkisp2_fmt_raw_pat_type bayer_pat;
	unsigned int direction;
};

static inline void
rkisp2_write(struct rkisp2_device *rkisp2, unsigned int addr, u32 val)
{
	writel(val, rkisp2->base_addr + addr);
	if (rkisp2->unite_base)
		writel(val, rkisp2->unite_base + addr);
}

/*
 * Dual-ISP ("unite") mode: each ISP core takes half of the frame, plus this
 * many extra columns on the inner side so that the filters see the same
 * neighbours as in a single-core run. 128 is Rockchip's value
 * (RKMOUDLE_UNITE_EXTEND_PIXEL). The left core is the one at base_addr and
 * the right core is the second window.
 */
#define RKISP2_UNITE_EXTEND_PIXEL	128

static inline bool rkisp2_is_unite(const struct rkisp2_device *rkisp2)
{
	return !!rkisp2->unite_base;
}

/*
 * Where the frame is cut between the two cores: half of the width, rounded up
 * to 16 pixels. The right core's output starts there, and it has to start on
 * a 16 byte boundary in the buffer for every pixel format (the luma plane of
 * NV12, one byte per pixel, is the strictest). Cutting at exactly half leaves
 * the last pixels of a row unwritten when half the width is not a multiple of
 * 16, for example 3864.
 */
static inline u32 rkisp2_unite_split(u32 width)
{
	return ALIGN(width / 2, 16);
}

/* Columns core 0 or 1 outputs, for a frame that is width wide. */
static inline u32 rkisp2_core_out_width(const struct rkisp2_device *rkisp2,
					unsigned int core, u32 width)
{
	if (!rkisp2->unite_base)
		return width;

	return core ? width - rkisp2_unite_split(width) :
		      rkisp2_unite_split(width);
}

/* Columns a core takes in: its output plus the overlap on its inner side. */
static inline u32 rkisp2_core_width(const struct rkisp2_device *rkisp2,
				    unsigned int core, u32 width)
{
	return rkisp2_core_out_width(rkisp2, core, width) +
	       (rkisp2->unite_base ? RKISP2_UNITE_EXTEND_PIXEL : 0);
}

static inline void
rkisp2_write_left(struct rkisp2_device *rkisp2, unsigned int addr, u32 val)
{
	writel(val, rkisp2->base_addr + addr);
}

static inline void
rkisp2_write_right(struct rkisp2_device *rkisp2, unsigned int addr, u32 val)
{
	if (rkisp2->unite_base)
		writel(val, rkisp2->unite_base + addr);
}

/* A register that has one value on the left core and another on the right. */
static inline void
rkisp2_write_split(struct rkisp2_device *rkisp2, unsigned int addr, u32 left,
		   u32 right)
{
	rkisp2_write_left(rkisp2, addr, left);
	rkisp2_write_right(rkisp2, addr, right);
}

static inline unsigned int rkisp2_num_cores(const struct rkisp2_device *rkisp2)
{
	return rkisp2->unite_base ? 2 : 1;
}

/* Core 0 is the left (or only) core and core 1 the right one. */
static inline u32 rkisp2_read_core(struct rkisp2_device *rkisp2,
				   unsigned int core, unsigned int addr)
{
	return readl((core ? rkisp2->unite_base : rkisp2->base_addr) + addr);
}

static inline void rkisp2_write_core(struct rkisp2_device *rkisp2,
				     unsigned int core, unsigned int addr,
				     u32 val)
{
	writel(val, (core ? rkisp2->unite_base : rkisp2->base_addr) + addr);
}

/*
 * Measurement grids in unite mode. Rockchip's userspace gives each core its
 * own parameters; here the IPA gives one set for the whole frame, so each core
 * measures half of it with cells half as wide. A grid of n columns becomes n
 * columns on each core, and two neighbouring half cells make one cell of the
 * grid the IPA asked for. The left core's column k belongs to column k / 2 and
 * the right core's to column (k + n) / 2. The right core's input starts
 * RKISP2_UNITE_EXTEND_PIXEL columns before the middle of the frame, so its
 * window starts that far in.
 */
static inline unsigned int rkisp2_unite_col(unsigned int core, unsigned int k,
					    unsigned int n)
{
	return core ? (k + n) / 2 : k / 2;
}

static inline void rkisp2_unite_window(unsigned int core, u32 h_size,
				       u32 h_offs, u32 *size, u32 *offs)
{
	*size = (h_size / 2) & ~1u;
	*offs = h_offs / 2 + (core ? RKISP2_UNITE_EXTEND_PIXEL : 0);
}

/*
 * Interrupt status. In unite mode the right core finishes last and Rockchip's
 * driver works from its status, so the interrupt handlers do too: the left
 * core's flags are only cleared (see rkisp2_unite_take_left()).
 */
static inline void __iomem *rkisp2_irq_base(struct rkisp2_device *rkisp2)
{
	return rkisp2->unite_base ? rkisp2->unite_base : rkisp2->base_addr;
}

/* Clear a pending interrupt on the second window after the primary ack. */
static inline void
rkisp2_unite_ack(struct rkisp2_device *rkisp2, unsigned int mis, unsigned int icr)
{
	u32 status;

	if (!rkisp2->unite_base)
		return;

	status = readl(rkisp2->unite_base + mis);
	if (status)
		writel(status, rkisp2->unite_base + icr);
}

static inline u32 rkisp2_read(struct rkisp2_device *rkisp2, unsigned int addr)
{
	return readl(rkisp2->base_addr + addr);
}

/*
 * rkisp2_cap_enum_mbus_codes - A helper function that return the i'th supported mbus code
 *				of the capture entity. This is used to enumerate the supported
 *				mbus codes on the source pad of the resizer.
 *
 * @cap:  the capture entity
 * @code: the mbus code, the function reads the code->index and fills the code->code
 */
int rkisp2_cap_enum_mbus_codes(struct rkisp2_capture *cap,
			       struct v4l2_subdev_mbus_code_enum *code);

/*
 * rkisp2_mbus_info_get_by_index - Retrieve the ith supported mbus info
 *
 * @index: index of the mbus info to fetch
 */
const struct rkisp2_mbus_info *rkisp2_mbus_info_get_by_index(unsigned int index);

/*
 * rkisp2_sd_adjust_crop_rect - adjust a rectangle to fit into another rectangle.
 *
 * @crop:   rectangle to adjust.
 * @bounds: rectangle used as bounds.
 */
void rkisp2_sd_adjust_crop_rect(struct v4l2_rect *crop,
				const struct v4l2_rect *bounds);

/*
 * rkisp2_sd_adjust_crop - adjust a rectangle to fit into media bus format
 *
 * @crop:   rectangle to adjust.
 * @bounds: media bus format used as bounds.
 */
void rkisp2_sd_adjust_crop(struct v4l2_rect *crop,
			   const struct v4l2_mbus_framefmt *bounds);

/*
 * rkisp2_mbus_info_get_by_code - get the isp info of the media bus code
 *
 * @mbus_code: the media bus code
 */
const struct rkisp2_mbus_info *rkisp2_mbus_info_get_by_code(u32 mbus_code);

/* irq handlers */
bool rkisp2_irq_storm_guard(struct rkisp2_device *rkisp2,
			    enum rkisp2_irq_line line);
irqreturn_t rkisp2_isp_isr(int irq, void *ctx);
irqreturn_t rkisp2_capture_isr(int irq, void *ctx);
irqreturn_t rkisp2_mipi_isr(int irq, void *ctx);
void rkisp2_dmarx_isr(struct rkisp2_device *rkisp2, u32 status);
void rkisp2_dmarx_isp_vstart(struct rkisp2_device *rkisp2);
bool rkisp2_dmarx_isp_frame_end(struct rkisp2_device *rkisp2);
void rkisp2_dmarx_path_started(struct rkisp2_capture *cap, bool forced);
bool rkisp2_dmarx_input_done(struct rkisp2_device *rkisp2);
bool rkisp2_dmarx_hdr_x2(struct rkisp2_device *rkisp2);
void rkisp2_params_isr(struct rkisp2_params *params, bool idle);
void rkisp2_params_cac_trace_wd(struct rkisp2_params *params);
void rkisp2_params_ldch_wd(struct rkisp2_params *params);
void rkisp2_params_hdrmge_rdbk_x2(struct rkisp2_params *params);
irqreturn_t rkisp2_stats_isr_eof(struct rkisp2_stats *stats);

/* TEMPORARY: hard IRQ time counters (isr_time module param). */
enum rkisp2_isr_time_id {
	RKISP2_ISR_TIME_ISP,
	RKISP2_ISR_TIME_EOF,
	RKISP2_ISR_TIME_AF,
	RKISP2_ISR_TIME_NUM,
};

void rkisp2_isr_time_add(enum rkisp2_isr_time_id id, u64 ns);

/* register/unregisters functions of the entities */
int rkisp2_capture_devs_register(struct rkisp2_device *rkisp2);
void rkisp2_capture_devs_unregister(struct rkisp2_device *rkisp2);

int rkisp2_isp_register(struct rkisp2_device *rkisp2);
void rkisp2_isp_unregister(struct rkisp2_device *rkisp2);
int rkisp2_dmarx_register(struct rkisp2_device *rkisp2);
void rkisp2_dmarx_unregister(struct rkisp2_device *rkisp2);

int rkisp2_params_register(struct rkisp2_device *rkisp2);
void rkisp2_params_unregister(struct rkisp2_device *rkisp2);
void rkisp2_params_pre_configure(struct rkisp2_params *params,
				 enum rkisp2_fmt_raw_pat_type bayer_pat,
				 const struct v4l2_mbus_framefmt *sink_frm,
				 const struct v4l2_mbus_framefmt *mp_src_frm,
				 const struct v4l2_mbus_framefmt *sp_src_frm);
void rkisp2_params_post_configure(struct rkisp2_params *params);
int rkisp2_params_bay3d_start(struct rkisp2_params *params,
			      const struct v4l2_mbus_framefmt *sink_frm,
			      bool bayer);
void rkisp2_params_bay3d_stop(struct rkisp2_params *params);
unsigned int rkisp2_params_bay3d_max_mib(void);

void rkisp2_resizer_configure(struct rkisp2_resizer *rsz,
			      struct v4l2_rect *crop);
void rkisp2_resizer_pre_configure(struct rkisp2_device *rkisp2,
				  const struct v4l2_mbus_framefmt *sink_frm,
				  const struct v4l2_mbus_framefmt *mp_src_frm,
				  const struct v4l2_mbus_framefmt *sp_src_frm);
void rkisp2_resizer_devs_init(struct rkisp2_device *rkisp2);

int rkisp2_stats_register(struct rkisp2_device *rkisp2);
void rkisp2_stats_unregister(struct rkisp2_device *rkisp2);

#if IS_ENABLED(CONFIG_DEBUG_FS)
void rkisp2_debug_init(struct rkisp2_device *rkisp2);
void rkisp2_debug_cleanup(struct rkisp2_device *rkisp2);
#else
static inline void rkisp2_debug_init(struct rkisp2_device *rkisp2)
{
}
static inline void rkisp2_debug_cleanup(struct rkisp2_device *rkisp2)
{
}
#endif

#endif /* _RKISP2_COMMON_H */
