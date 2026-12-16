#!/usr/bin/env python3
"""rkcam-view: libcamera Python viewer, no SDL (MJPEG over HTTP). Needs only PIL.

Run on the board (no other cam process may be running):
  python3 rkcam-view.py --camera 0 --size 1920x1080 --port 8080 --stats
then open http://<board-ip>:8080/ in a browser (stream at /stream.mjpg).
Autofocus: --af manual|auto|continuous (default continuous; skipped if no AfMode),
  --lens DIOPTRES (manual), GET /af re-triggers a scan in auto mode.
Frame rate is PINNED (never changes automatically): default holds the mode's max fps
(FrameDurationLimits=(minDur,minDur), includes the 640 MPix/s per-ISP cap); --fps N pins
to N (clamped to the allowed range, logged); --fps auto restores AE-driven (min,max).
AE then keeps exposure within the frame duration and raises gain: dim scenes get noisier.
Stats report the CAMERA rate (SensorTimestamp deltas) separately from the served rate.
Options: --camera 0|1  --size WxH  --scale 0.5  --fps N|auto  --quality 75 --subsampling 2 --gray
  --stream main|raw  --backend mjpeg|file|opencv  --out DIR --frames N
  --stats (fps/seq-gap overlay)  --port 8080
Backends: mjpeg (default), file (save N JPEGs to --out), opencv (cv2.imshow,
needs cv2 + a display; not installed on the stock board).
main stream: NV12 if supported else UYVY/YUYV, converted via PIL channel ops
(stride-aware, no numpy). raw: SRGGB10-style Bayer, half-res 2x2 bin preview.
PYTHONPATH=/usr/lib/python3/dist-packages if `import libcamera` fails.
Ctrl-C/SIGTERM: queued requests are drained, then camera stop/release.
"""
import argparse, io, mmap, os, selectors, signal, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
sys.path.append("/usr/lib/python3/dist-packages")
import libcamera as lc
from PIL import Image, ImageDraw, ImageFont

p = argparse.ArgumentParser()
p.add_argument("--camera", type=int, default=0)
p.add_argument("--size"); p.add_argument("--fps", help="N: pin to N fps; auto: let AE vary; default: pin to mode max")
p.add_argument("--scale", type=float, default=0.5)
p.add_argument("--quality", type=int, default=75)
p.add_argument("--subsampling", type=int, choices=[0, 1, 2], default=2, help="JPEG chroma: 0=4:4:4 1=4:2:2 2=4:2:0 (fastest)")
p.add_argument("--gray", action="store_true", help="Y plane only (fastest, monochrome)")
p.add_argument("--stream", choices=["main", "raw"], default="main")
p.add_argument("--backend", choices=["mjpeg", "file", "opencv"], default="mjpeg")
p.add_argument("--port", type=int, default=8080)
p.add_argument("--out", default="frames"); p.add_argument("--frames", type=int, default=3)
p.add_argument("--stats", action="store_true")
p.add_argument("--af", choices=["manual", "auto", "continuous"], default="continuous",
               help="autofocus mode (needs AfMode control); auto: trigger at start and on GET /af")
p.add_argument("--lens", type=float, help="LensPosition in dioptres (used with --af manual)")
p.add_argument("--seconds", type=float, default=0, help="auto-exit (0=run forever)")
a = p.parse_args()

stop = False
def _sig(*_): global stop; stop = True
signal.signal(signal.SIGINT, _sig); signal.signal(signal.SIGTERM, _sig)

# ---- pixel conversion: all PIL (C) channel ops, explicit stride ----
def to_image(mm, plane_off, fmt, w, h, stride, k=1):
    def view(off, size): return memoryview(mm)[off:off + size]
    if fmt == "NV12":
        # reduce BEFORE colour work; JPEG is saved straight from YCbCr (no RGB conversion)
        y = Image.frombuffer("L", (w, h), view(plane_off[0], stride * h), "raw", "L", stride, 1)
        if k > 1: y = y.reduce(k)
        if a.gray: return y
        uv = Image.frombuffer("LA", (w // 2, h // 2), view(plane_off[1], stride * h // 2), "raw", "LA", stride, 1)
        def fit(c):  # chroma plane to the (reduced) luma size
            if c.size == y.size: return c
            r = c.size[0] // y.size[0]
            return c.reduce(r) if r > 1 and c.size[0] == r * y.size[0] and c.size[1] == r * y.size[1] else c.resize(y.size, Image.NEAREST)
        cb, cr = uv.split()
        return Image.merge("YCbCr", (y, fit(cb), fit(cr)))
    if fmt in ("UYVY", "YUYV"):
        q = Image.frombuffer("RGBA", (w // 2, h), view(plane_off[0], stride * h), "raw", "RGBA", stride, 1)
        c = q.split()  # 4 bytes = 2 pixels
        if fmt == "UYVY": cb, y, cr = c[0], c[1], c[2]
        else: y, cb, cr = c[0], c[1], c[3]
        return Image.merge("YCbCr", (y, cb, cr)).convert("RGB")  # w/2 x h
    if fmt.startswith("S") and "10" in fmt or fmt.startswith("S") and "12" in fmt:
        sh = 0.25 if "10" in fmt else 0.0625
        if fmt.endswith("P"): raise SystemExit("packed raw (CSI2P) not supported; use unpacked SRGGB10")
        raw = Image.frombuffer("I;16", (w, h), view(plane_off[0], stride * h), "raw", "I;16", stride, 1)
        g = raw.convert("I").point(lambda i: i * sh).convert("L")
        d = g.tobytes()
        top = Image.frombuffer("LA", (w // 2, h // 2), d, "raw", "LA", 2 * w, 1)
        bot = Image.frombuffer("LA", (w // 2, h // 2), d[w:], "raw", "LA", 2 * w, 1)
        A, B = top.split(); C, D = bot.split()
        m = {"SRGGB": (A, (B, C), D), "SBGGR": (D, (B, C), A),
             "SGBRG": (C, (A, D), B), "SGRBG": (B, (A, D), C)}[fmt[:5]]
        from PIL import ImageOps  # crude per-channel stretch stands in for AWB/gamma
        return Image.merge("RGB", [ImageOps.autocontrast(c, 1) for c in (m[0], Image.blend(*m[1], 0.5), m[2])])
    raise SystemExit("unsupported pixel format " + fmt)

K = max(1, int(round(1 / a.scale))) if a.scale < 1 else 1  # integer box-reduce factor before conversion

# ---- output sinks ----
af_req = [False]
cond = threading.Condition(); latest = [None, 0]; clients = [0]
class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"
    def log_message(self, *x): pass
    def do_GET(self):
        if self.path in ("/", "/index.html"):
            b = b'<html><body style="margin:0;background:#000"><img src="/stream.mjpg" style="max-width:100vw"></body></html>'
            self.send_response(200); self.send_header("Content-Type", "text/html")
            self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b); return
        if self.path == "/af":
            af_req[0] = True
            b = b"AF trigger queued\n"
            self.send_response(200); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b); return
        self.send_response(200)
        self.send_header("Content-Type", "multipart/x-mixed-replace; boundary=frame"); self.end_headers()
        clients[0] += 1; seen = 0
        try:
            while not stop:
                with cond:
                    cond.wait_for(lambda: latest[1] != seen or stop, 1.0)
                    jpg, seen = latest[0], latest[1]
                if jpg is None: continue
                self.wfile.write(b"--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %d\r\n\r\n" % len(jpg) + jpg + b"\r\n")
        except OSError:
            pass
        finally:
            clients[0] -= 1

# ---- camera setup ----
cm = lc.CameraManager.singleton()
cam = cm.cameras[a.camera]
cam.acquire()
cfg = cam.generate_configuration([lc.StreamRole.Raw if a.stream == "raw" else lc.StreamRole.Viewfinder])
sc = cfg.at(0); sc.buffer_count = 10
if a.size: sc.size = lc.Size(*map(int, a.size.lower().split("x")))
if a.stream == "main":
    sc.pixel_format = lc.PixelFormat("NV12")
    if cfg.validate() == lc.CameraConfiguration.Status.Invalid: raise SystemExit("invalid config")
fmt = str(sc.pixel_format)
if a.stream == "main" and fmt not in ("NV12", "UYVY", "YUYV"):
    raise SystemExit("main stream format %s not handled" % fmt)
cfg.validate(); cam.configure(cfg)
W, H_, stride = sc.size.width, sc.size.height, sc.stride
print("camera %d: %s %dx%d stride %d" % (a.camera, fmt, W, H_, stride), file=sys.stderr)
stream = sc.stream
alloc = lc.FrameBufferAllocator(cam); alloc.allocate(stream)
bufs = alloc.buffers(stream)
maps = {}
for b in bufs:
    pl = b.planes
    size = max(x.offset + x.length for x in pl)
    maps[b] = (mmap.mmap(pl[0].fd, size, mmap.MAP_SHARED, mmap.PROT_READ), [x.offset for x in pl])
    if len(pl) < 2: maps[b][1].append(0)
ctrls = {}
C = lc.controls
fdl = None
if C.FrameDurationLimits in cam.controls:
    ci = cam.controls[C.FrameDurationLimits]
    def _ints(x):  # ControlInfo min/max may be a scalar or a sequence depending on the bindings
        try: return [int(v) for v in x]
        except TypeError: return [int(x)]
    mn = _ints(ci.min); mx = _ints(ci.max)
    lo, hi = mn[0], mx[-1]  # shortest allowed duration, longest allowed duration (us)
    if a.fps == "auto": fdl = (lo, hi)
    elif a.fps:
        want = int(round(1e6 / float(a.fps))); d = min(max(want, lo), hi)
        if d != want: print("fps %s outside allowed %.2f..%.2f: clamped to %.2f" % (a.fps, 1e6 / hi, 1e6 / lo, 1e6 / d), file=sys.stderr)
        fdl = (d, d)
    else: fdl = (lo, lo)
    print("FrameDurationLimits=(%d,%d) us -> %s fps (allowed %d..%d us)" % (fdl + ("%.2f" % (1e6 / fdl[0]) if fdl[0] == fdl[1] else "%.2f..%.2f" % (1e6 / fdl[1], 1e6 / fdl[0]), lo, hi)), file=sys.stderr)
    ctrls[C.FrameDurationLimits] = fdl
else:
    print("no FrameDurationLimits control; fps not pinned", file=sys.stderr)
af_ok = hasattr(C, "AfMode") and C.AfMode in cam.controls
afm = {"manual": C.AfModeEnum.Manual, "auto": C.AfModeEnum.Auto, "continuous": C.AfModeEnum.Continuous} if af_ok else {}
if af_ok:
    ctrls[C.AfMode] = afm[a.af]
    if a.lens is not None and a.af == "manual":
        if C.LensPosition in cam.controls: ctrls[C.LensPosition] = a.lens
        else: print("LensPosition control missing, --lens ignored", file=sys.stderr)
    print("AF: AfMode=%s%s" % (a.af, " LensPosition=%.2f" % a.lens if "LensPosition" in str(ctrls) or (a.lens is not None and a.af == "manual") else ""), file=sys.stderr)
else:
    print("AF: camera has no AfMode control, skipping", file=sys.stderr)
first_req = [True]
def new_req(fb):
    r = cam.create_request(); r.add_buffer(stream, fb)
    if fdl: r.set_control(C.FrameDurationLimits, fdl)  # re-applied every request: never drifts
    if af_ok and a.af == "auto" and (first_req[0] or af_req[0]):
        r.set_control(C.AfTrigger, C.AfTriggerEnum.Start); first_req[0] = af_req[0] = False
        print("AF: trigger start", file=sys.stderr)
    cam.queue_request(r)
afs = [None, None]  # last AfState, LensPosition
srv = None
if a.backend == "mjpeg":
    srv = ThreadingHTTPServer(("0.0.0.0", a.port), H); srv.daemon_threads = True
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    print("serving http://0.0.0.0:%d/" % a.port, file=sys.stderr)
if a.backend == "file": os.makedirs(a.out, exist_ok=True)
cv2 = None
if a.backend == "opencv":
    import cv2, numpy as np
cam.start(ctrls)
for b in bufs:
    new_req(b)
outstanding = len(bufs)  # (Request.reuse() stalled the ISP queue here; fresh requests per frame)

_fonts = {}
def _font(sz):
    """Scalable font if available (Pillow>=10.1 load_default(size) or a DejaVu TTF), else None (bitmap fallback)."""
    if sz not in _fonts:
        f = None
        try: f = ImageFont.load_default(size=sz)
        except Exception:
            for pth in ("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"):
                try: f = ImageFont.truetype(pth, sz); break
                except Exception: pass
        _fonts[sz] = f
    return _fonts[sz]

_bar = {}  # cached stats bar + composite canvas (bar rebuilt only on text change, max 2x/s)
def draw_overlay(im, lines):
    """Stats bar BELOW the image (nothing covers the picture); canvas and bar are reused across frames."""
    w, h = im.size; sz = max(16, w // 48); f = _font(sz); lh = sz + 6; bh = lh * len(lines) + 12
    key = (im.mode, im.size, len(lines)); c = _bar
    if c.get("key") != key: c.update(key=key, canvas=Image.new(im.mode, (w, h + bh)), t=0, lines=None)
    now = time.time()
    if c["lines"] != lines and now - c["t"] >= 0.5:
        bar = Image.new("RGB", (w, bh), (16, 16, 20))
        if f is not None:
            d = ImageDraw.Draw(bar)
            for i, s in enumerate(lines): d.text((12, 6 + i * lh), s, font=f, fill=(255, 255, 60))
        else:  # no scalable font: draw bitmap text small, then upscale
            k = max(2, sz // 9); tile = Image.new("RGB", (max(len(s) for s in lines) * 6 + 8, 12 * len(lines) + 6), (16, 16, 20))
            td = ImageDraw.Draw(tile)
            for i, s in enumerate(lines): td.text((4, 3 + i * 12), s, fill=(255, 255, 60))
            bar.paste(tile.resize((tile.width * k, tile.height * k), Image.NEAREST), (0, 4))
        c["canvas"].paste(bar.convert(im.mode), (0, h)); c.update(lines=lines, t=now)
    c["canvas"].paste(im, (0, 0))
    return c["canvas"]

# ---- worker: convert/scale/bar/encode off the capture loop; single latest-frame slot, drops when busy ----
slot = [None]; busy = [False]; slot_cv = threading.Condition(); st = {"enc_ms": 0.0, "n": 0, "saved": 0}
def worker():
    global stop
    while True:
        with slot_cv:
            slot_cv.wait_for(lambda: slot[0] is not None or stop, 0.5)
            job, slot[0] = slot[0], None; busy[0] = job is not None  # busy: capture loop skips the (GIL-holding) buffer copy
        if job is None:
            if stop: return
            continue
        data, offs, info = job; te = time.perf_counter()
        im = to_image(data, offs, fmt, W, H_, stride, K)
        tw, th = int(W * a.scale), int(H_ * a.scale)
        if im.size != (tw, th): im = im.resize((tw, th), Image.BILINEAR if a.scale >= 1 else Image.NEAREST)
        if a.stats:
            cr, sf, seq, gp, af = info
            lines = ["cam %.1f fps   served %.1f fps" % (cr, sf), "seq %d   gaps %d" % (seq, gp)]
            if af_ok: lines.append("AF %s   lens %s" % (af[0], "%.2f" % af[1] if af[1] is not None else "-"))
            im = draw_overlay(im, lines)
        if a.backend == "opencv":
            cv2.imshow("rkcam", np.asarray(im.convert("RGB"))[:, :, ::-1]); cv2.waitKey(1)
        elif a.backend == "file":
            im.save("%s/frame%03d.jpg" % (a.out, st["saved"]), quality=a.quality, subsampling=a.subsampling); st["saved"] += 1
            if st["saved"] >= a.frames: stop = True
        else:
            bio = io.BytesIO(); im.save(bio, "JPEG", quality=a.quality, subsampling=a.subsampling)
            with cond: latest[0] = bio.getvalue(); latest[1] += 1; cond.notify_all()
        dt = (time.perf_counter() - te) * 1000
        st["n"] += 1; st["enc_ms"] = 0.9 * st["enc_ms"] + 0.1 * dt if st["enc_ms"] else dt
        busy[0] = False
wt = threading.Thread(target=worker, daemon=True); wt.start()

sel = selectors.DefaultSelector(); sel.register(cm.event_fd, selectors.EVENT_READ)
ts_first = ts_last = None; cfps = 0.0; ts_l = None; nenc = nencl = 0; sfps = 0.0
n = lastseq = gaps = 0; t0 = tl = time.time(); nl = 0; fps = 0.0; enc_ms = 0.0
deadline = t0 + a.seconds if a.seconds else None
draining = False
while outstanding > 0:
    if (stop or (deadline and time.time() > deadline)) and not draining:
        draining = True; td = time.time(); print("stopping, draining %d requests" % outstanding, file=sys.stderr)
    if draining and time.time() - td > 1.0: break  # pipeline holds a few reqs until stop(); cancel them
    sel.select(0.2)
    batch = cm.get_ready_requests()
    data = None
    for k, r in enumerate(batch):
        outstanding -= 1
        fb = r.buffers[stream]; ok = r.status == lc.Request.Status.Complete
        seq = fb.metadata.sequence if ok else lastseq
        if ok and n and seq != lastseq + 1: gaps += seq - lastseq - 1
        lastseq = seq; n += 1
        if ok:
            tsn = r.metadata.get(C.SensorTimestamp)
            if tsn is not None:
                if ts_last is not None and tsn > ts_last: cfps = 0.9 * cfps + 0.1 * 1e9 / (tsn - ts_last) if cfps else 1e9 / (tsn - ts_last)
                ts_last = tsn
        if ok and af_ok:
            md = r.metadata; afstate = md.get(C.AfState); lp = md.get(C.LensPosition)
            if afstate is not None and (afstate != afs[0] or n % 30 == 0): print("AF state %s lens %s" % (afstate, lp), file=sys.stderr)
            afs[0], afs[1] = afstate, lp
        # encode only the newest frame of a batch (never fall behind: starving the ISP queue stalls it)
        want = ok and k == len(batch) - 1 and not draining and (a.backend != "mjpeg" or clients[0]) \
            and (a.backend != "file" or st["saved"] < a.frames) and not busy[0] and slot[0] is None
        mm, offs = maps[fb]
        if want: data = mm[:]  # copy, then requeue at once
        if not draining:
            new_req(fb); outstanding += 1
    if data is not None:  # hand over the newest frame; an unconsumed older one is dropped (never blocks)
        with slot_cv:
            slot[0] = (data, offs, (cfps if cfps > 0 else fps, sfps, lastseq, gaps, tuple(afs))); slot_cv.notify()
    now = time.time()
    if now - tl >= 2:
        nenc = st["n"]; fps = (n - nl) / (now - tl); sfps = (nenc - nencl) / (now - tl); tl, nl, nencl = now, n, nenc
        print("cam %.1f fps (ts %.1f) served %.1f seq %d gaps %d clients %d enc %.0f ms" % (fps, cfps, sfps, lastseq, gaps, clients[0], st["enc_ms"]), file=sys.stderr)

stop = True
with slot_cv: slot_cv.notify_all()
wt.join(2)
cam.stop()
time.sleep(0.2)
for r in cm.get_ready_requests(): pass
if srv: srv.shutdown(); srv.server_close()
del alloc
cam.release()
print("clean stop: %d frames, %d gaps" % (n, gaps), file=sys.stderr)
