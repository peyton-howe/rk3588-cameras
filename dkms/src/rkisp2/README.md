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
remaining known difference is that this driver forces a shadow update
(`ISP_CFG_UPD`) for every params buffer, which vendor's single-sensor path
never does while streaming.

Until that is resolved, `buf_prepare` rejects an enabled LDCH block with
`-EINVAL` ("LDCH unsupported: stalls the ISP (MAP_ERR)"). A disable is
always accepted. For board tests only, load the module with
`ldch_experimental=1` (read-only at runtime):

    echo "options rockchip_isp2 ldch_experimental=1" | sudo tee /etc/modprobe.d/rkisp2-ldch.conf
    # if rockchip-isp2 is in the initramfs: sudo update-initramfs -u
    sudo reboot
    cat /sys/module/rockchip_isp2/parameters/ldch_experimental   # Y
