# rkcam-view.py
libcamera Python MJPEG viewer (no SDL; needs only PIL + libcamera bindings, both on the ROCK 5B+).
Run on the board: `python3 rkcam-view.py --camera 0 --size 1920x1080 --stats`, open http://<board>:8080/.
Stop with Ctrl-C (drains, then camera.stop()). Note: Request.reuse() stalls the ISP queue here, so fresh requests are used.
