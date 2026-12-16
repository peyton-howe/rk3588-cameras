# rkisp2 out-of-tree staging

Sources extracted from `0002-media-rockchip-rkisp2.patch` plus
`0007-media-rkisp2-v4l2-isp-compat.patch`.

Before enabling in `dkms.conf`:

1. Use `Makefile.oot` (or merge it into `Makefile`) so the module builds
   without in-tree `CONFIG_VIDEO_ROCKCHIP_ISP2`.
2. Ensure `V4L2_META_FMT_RKISP2_*` fourccs are available via the local
   `uapi/linux/media/rockchip/rkisp2-config.h` / compat header (do not patch Ubuntu’s `videodev2.h`).
3. Ship additive DT overlays that create ISP nodes if the stock board DT
   lacks them.

## LDCH is off by default (`ldch_experimental`)

On the ROCK 5B+ / IMX708 test board an enabled LDCH block stops the ISP.
The first LDCH frame completes, then `LDCH_STS` reports `MAP_ERR` (bit 29)
and no further frame ends arrive until the stream stops; a new stream
recovers. This happened with and without the 50 us pre-read guard, and with
one mesh as well as with two. The mesh layout, its sizes (`H_WSIZE` words,
16x8 px grid), the encoding and the registers match vendor and rkaiq. The
remaining known difference is that this driver forced a shadow update
(`ISP_CFG_UPD`) for every params buffer, which vendor's single-sensor path
never does while streaming. Readback streams still force it, but only
between two frames, with no frame in flight (see "Readback" below).

Until that is resolved, `buf_prepare` rejects an enabled LDCH block with
`-EINVAL` ("LDCH unsupported: stalls the ISP (MAP_ERR)"). A disable is
always accepted. For board tests only, set `ldch_experimental` (0644,
root only; read at every QBUF and at stream start, so set it while no
camera runs, and set it back to N afterwards):

    echo Y | sudo tee /sys/module/rockchip_isp2/parameters/ldch_experimental
    # ... LDCH tests ...
    echo N | sudo tee /sys/module/rockchip_isp2/parameters/ldch_experimental

or at load time (`options rockchip_isp2 ldch_experimental=1` in
`/etc/modprobe.d/`, then reboot).

The board stalls (2026-11, all at 1536x864, enabled mid-stream) did not
depend on the CSI link: readback feeds the ISP from memory at the
programmed size, every link and size error counter stayed 0, the stall came
at the same frame (the second LDCH frame) in every run, and an all-zero
mesh stalled the same way.

## LDCH experiment modes (`ldch_mode`)

With `ldch_experimental=1`, the writable parameter `ldch_mode` (0644,
default 0) selects how an LDCH block is programmed and latched, so one boot
can test several hypotheses about the stall. It is read once per stream, at
stream start; a write while streaming applies to the next stream. Dual-ISP
mode always uses mode 0 (LDCH is refused there anyway). Writes above the
highest mode are refused with `-EINVAL`.

    echo N | sudo tee /sys/module/rockchip_isp2/parameters/ldch_mode

The kernel log names the mode at every stream start ("LDCH experimental:
ldch_mode N"), and warns once per stream at the first frame end that sees
`LDCH_STS` `MAP_ERR` ("LDCH MAP_ERR at the end of frame N").

| Mode | Forced `ISP_CFG_UPD` | Other |
|---|---|---|
| 0 | every params buffer | pre-read guard: `LDCH_STS` bit 0 set for the update, 50 us, cleared (8ae1c5e) |
| 1 | none while LDCH is on or a buffer changes it (vendor single sensor) | `LDCH_STS` bit 0 stays set |
| 2 | only for the buffer that enables LDCH from off, none while it is on | bit 0 stays set; one pre-read at the enable, then frame-end pre-reads only (vendor stream start) |
| 3 | as mode 1 | two-step enable: the LDCH buffer writes base/sizes with bit 0 clear, the next buffer sets bit 0 (after writing `MAP_ERR` back if it reads set) |
| 4 | as mode 2 (the mesh buffer and the enable buffer are both forced, LDCH off before each) | two-step enable as mode 3 |
| 5 | as mode 2 | vendor big mode rule for the whole stream: `ISP_CTRL1` bits 28/29 cleared after every buffer when the sink is at most 2688 wide and 2688x1536 (HIST_BIG/CAC always set them; vendor only above that). Changes the HIST_BIG grid; do not combine with CAC |
| 6 | as mode 1 | `LDCH_STS` bit 31 (`FORCE_UPD`) written with bit 0 at every enable or new mesh (ISP39 reloads LDCH that way) |
| 7 | every params buffer | vendor's multi-sensor readback guard byte for byte (rkisp.c:934-938): as mode 0, but after the 50 us `LDCH_STS` is read back and written with only bits 0 and 31 cleared, so a set `MAP_ERR` (bit 29) and bit 30 are written back as read (mode 0 writes them as 0). Tests "MAP_ERR is write-1-to-clear and vendor clears it every frame" |
| 8 | as mode 1 | at every frame end while LDCH is on, a set `MAP_ERR` is written back (write-1-to-clear attempt) before the next buffer and readback frame; counted (`ldch_updates ... clr N`) |
| 9 | every params buffer | mode 0's guard plus mode 5's big mode rule (is big mode alone the cause?) |

Debugfs `regs/ldch` (read it only while a stream runs) shows `ISP_CTRL`,
`ISP_CTRL1`, `ISP_RIS`, `ISP_ERR`, `ISP_FLAGS_SHD`, `MI_CTRL`, `MI_STATUS`,
`MI_RIS`, `MI_WR_CTRL2`, `MI_RD_CTRL2`, `GAIN_CTRL`, `LDCH_STS`, the LDCH
mesh DMA registers and CAC's for comparison, then the stream's mode, the
number of forced and latched applications while LDCH was on or changing,
the `MAP_ERR` count and first frame, the mode 8 `MAP_ERR` write-backs
(`clr`), and `LDCH_STS` sampled at the last
eight frame ends while LDCH was on.

## Bayer 3DNR size cap (`bay3d_max_mib`)

Bayer 3DNR allocates an IIR, a current and a downscaled frame per ISP core
at the first enabled 3DNR block of a stream. The read-only module parameter
`bay3d_max_mib` caps that allocation; the default, 16 MiB, admits the
largest sink proven on the board, 2304x1296 (12.9 MiB; 1536x864 needs
5.7 MiB). 4608x2592 needs 51.6 MiB and has not been run with 3DNR.

Measured at 2304x1296 with 3DNR on (IMX708, 1920x1080 UYVY out, exposure
locked, 600 frames, `bay3d_max_mib=16`, before the readback serialization
below):

| fps | ISP input | result |
| --- | --- | --- |
| 60 | 179 MP/s | 600/600, 60.0 fps steady |
| 90 | 269 MP/s | 600/600, 90.0 fps steady |
| 120 | 358 MP/s | ISP stopped after 4 frames, no interrupt storm; a plain `cam` run recovered |

The 120 fps stop was the readback overload: 3DNR's extra memory traffic
makes the ISP slower than the sensor. With the readback serialization the
ISP should drop frames there instead (`rawrd_frameloss`), at a delivered
rate below 120 fps. That is not yet measured on the board. Earlier, before
the interrupt fixes, 2304x1296 at 200 fps stopped and was followed by an
interrupt storm.

Over the cap an enabled 3DNR block is rejected at QBUF (`-EINVAL`), or
ignored when it was queued before stream start, with one ratelimited
warning:

    Bayer 3DNR for 4608x2592 needs 54120960 bytes, over the bay3d_max_mib=16 MiB cap: rejected (...)

To try full resolution:

    echo "options rockchip_isp2 bay3d_max_mib=64" | sudo tee /etc/modprobe.d/rkisp2-bay3d.conf
    # if rockchip-isp2 is in the initramfs: sudo update-initramfs -u
    sudo reboot
    cat /sys/module/rockchip_isp2/parameters/bay3d_max_mib   # 64

## Unite mode and the 3DNR cap as controls (`rkisp2_isp`)

The ISP subdevice has two read-only controls, defined and documented in
`uapi/linux/media/rockchip/rkisp2-config.h`, so that userspace (libcamera)
can learn the hardware setup before streaming without root:

| control | ID | value |
| --- | --- | --- |
| `RKISP2_CID_ISP_CORES` "ISP Cores" | `0x00982801` | 1, or 2 in dual-ISP (unite) mode |
| `RKISP2_CID_BAY3D_MAX_MIB` "Bayer 3DNR Memory Cap (MiB)" | `0x00982802` | `bay3d_max_mib` |

Unite mode is the `unite` overlay parameter (DT compatible
`rockchip,rk3588-isp-unite`). It is still one media device with one
`rkisp2_isp` entity, so the media graph alone does not show it. With two
cores the pixel throughput doubles, and 3DNR needs a set of buffers per core
(the header has the size formula). Both values are fixed at probe and load
time.

    v4l2-ctl -d /dev/v4l-subdev0 --list-ctrls
    # isp_cores 0x00982801 (int) : min=1 max=2 step=1 default=2 value=2 flags=read-only
    # bayer_3dnr_memory_cap_mib 0x00982802 (int) : min=0 max=2147483647 step=1 default=16 value=16 flags=read-only

## Readback (`rawrd_queue_max`, `rawrd_force_upd`, `rawrd_timeout_ms`)

libcamera feeds the ISP from memory: rkcif writes each raw frame, libcamera
queues it into `rkisp2_rawrd0`, and the ISP reads it back. As in vendor's
driver (`rkisp_check_idle()`), one raw frame is in flight at a time:

1. A read starts (`CSI2RX_CTRL0` enable, the same register as `MIPI_CTRL`)
   only when no frame is in flight: from `buf_queue` if the ISP is idle,
   otherwise when the frame before has ended.
2. A frame has ended when its ISP FRAME and the MI frame end of every
   output path that writes it have been handled, in either order. Its stats
   are read at FRAME. Its raw buffer is returned then.
3. At that point the next params buffer is applied, with no frame in
   flight, and then the next read starts.

A raw buffer that arrives while a frame is in flight waits. If more than
`rawrd_queue_max` (0644, default 1; 0 = no limit) are waiting, the oldest
is returned unread (`VB2_BUF_STATE_ERROR`) and counted. libcamera queues it
back to VICAP, and since request sequences come from the ISP `V_START`, it
sees fewer frames but no sequence gap. Input faster than the ISP (3DNR at
high frame rates, full resolution above ~55 fps) therefore drops frames
instead of stopping the ISP.

Params applied between frames are latched at once (`ISP_CFG_UPD`), with
no frame in flight, before the next read starts. `rawrd_force_upd=N`
(0644, experiments only) leaves the update to `CFG_UPD_PERMANENT`, as
vendor's single-sensor readback does. On the board that emptied the 3A
statistics (AE lite mean 0 and big AE `done=0` on every frame), so the
default is Y. `ldch_experimental=1` always forces.

debugfs (`/sys/kernel/debug/<isp>/`):

| file | counts |
| --- | --- |
| `rawrd_frameloss` | raw buffers returned unread |
| `rawrd_kick_isr` | reads started at a frame end (a buffer was waiting: backlog) |
| `rawrd_kick_idle` | reads started with the ISP idle (`buf_queue`, stream start) |
| `params_latched` | params applied but not latched by a forced update (0 unless `rawrd_force_upd=N`) |
| `rawrd_watchdog` | watchdog actions (below) |

**Watchdog (`rawrd_timeout_ms`, 0644, default 1000, 0 = off).** A frame
still in flight that long after its read started is given up, on the
driver's own workqueue (`<isp>-rdbk`). A read takes one frame of ISP time
(~18 ms at 4608x2592), and the watchdog only runs while one is in flight
and an output path streams.

- If the frame's ISP FRAME came and an MI frame end did not, the frame is
  completed as usual: "readback: frame ends ... frame completed".
- Otherwise its raw buffer is returned unread and the next waiting one is
  read. The same buffer is never read again, and no params are applied:
  "readback: no frame end ... frame dropped, next read started".
  libcamera misses at most that frame's sequence.
- If the next frame does not end either, reads stop and every raw buffer
  is returned at once until the stream restarts:
  "readback: again no frame end ... reads stopped, restart the stream"
  (KERN_ERR). A later ISP frame end resumes them.

The stream-stop and storm dumps end their MI line with
`readback busy V_START ends ... of ... frameloss ... watchdog ... stalled ...`.

## ISP interrupts

The ISP has two interrupt lines: `isp_irq` (ISP and 3A status, level-high,
SPI 131) and `mi_irq` (memory interface, SPI 133). A healthy stream takes
about two `isp_irq` per frame (V_START, FRAME) and one or two `mi_irq`.

**3A engines.** The 3A measurement engines (AE lite, big AE 1-3, hist lite
and big, AWB, AF) signal "done" in `ISP_3A_RIS`. As in vendor for Bayer
output, none of these bits is unmasked in `ISP_3A_IMSC`: the frame end
samples `ISP_3A_RIS`, reads the engines a params block enabled
(`params.meas_3a`) and clears the bits it read on every core, with or
without a free stats buffer. Earlier builds unmasked the done bits, never
read `ISP_3A_MIS` in the interrupt handler and cleared them only at the
frame end with a free stats buffer. From each engine's done to the frame end
the level line re-entered the handler, which returned `IRQ_NONE`: about
106k interrupts/s at 60 fps (1,770 per frame), and an endless storm if the
ISP stopped before its frame end. The handler now also reads `ISP_3A_MIS`;
a pending bit there means a 3A interrupt was unmasked by mistake: it is
cleared, the 3A mask is zeroed again, debugfs `stats3a_irq` counts it and
the kernel log says "unexpected 3A interrupt".

**Storm guard.** Both handlers count their entries in 10 ms windows. Above
5,000 entries in 10 ms (500k/s; a healthy stream needs at most ~15, the
old 3A hold gave ~1,060, the 3DNR stall storm ~10,000) the handler logs at
KERN_ERR, which reaches a `quiet` serial console:

    interrupt storm on isp_irq: over 5000 entries in 10 ms, masking all ISP interrupts until the stream stops
    storm: complete_frames ... ISP RIS ... MIS ... ERR ... 3A RIS ... MIS ... IMSC ...
    storm: MI RIS ... STATUS ... BAY3D CTRL ... MI_ST ... RO_CNT ... rawrd0-2 streaming/curr/queued ...

then masks and clears every ISP, 3A, MI and MIPI interrupt on both cores and
returns `IRQ_NONE` until the next stream start. The stream is dead at that
point; stop it. If the line kept firing anyway, the kernel would see only
`IRQ_NONE` and disable it ("irq N: nobody cared"); the module then has to be
reloaded or the board rebooted.

**Stream-stop snapshot.** Every stream stop first logs the same two lines at
KERN_INFO, prefixed `stream stop:`, before the sensor is stopped and before
the ISP soft reset clears the registers. A stream that wedged without a
storm is thus recorded too (`journalctl -k`; KERN_INFO does not reach a
`quiet` console). A healthy stop shows `complete_frames` close to the
frames captured and empty `ISP MIS`/`3A MIS`.
