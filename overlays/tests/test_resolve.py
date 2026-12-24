"""Round-trip the FDT rewriter without dtc."""

import importlib.util
import struct
import tempfile
import unittest
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1] / "scripts" / "resolve-overlay.py"
spec = importlib.util.spec_from_file_location("resolve_overlay", MODULE)
resolve = importlib.util.module_from_spec(spec)
spec.loader.exec_module(resolve)


def sensor_tree():
    root = resolve.Node("")
    fixups = resolve.Node("__fixups__")
    fixups.props = [
        ("cam_port_sensor", b"/fragment@0:target:0\0"),
        ("cam_port_sensor_ep", b"/fragment@1:target:0\0"),
        ("cam_port_csi_ep", b"/fragment@2:target:0\0"),
        (
            "cam_port_reg",
            b"/fragment@0/__overlay__:vdig-supply:0\0"
            b"/fragment@0/__overlay__:vana1-supply:4\0",
        ),
        ("cam_isp", b"/fragment@3:target:0\0"),
        ("cam_isp_mmu", b"/fragment@4:target:0\0"),
        ("cru", b"/fragment@0/__overlay__:clocks:0\0"),
    ]
    frag0 = resolve.Node("fragment@0")
    ov0 = resolve.Node("__overlay__")
    ov0.props = [
        ("compatible", b"sony,imx708\0"),
        ("reg", struct.pack(">I", 0x1A)),
        ("status", b"okay\0"),
        ("orientation", struct.pack(">I", 2)),
        ("vdig-supply", struct.pack(">I", 0xFFFFFFFF)),
    ]
    frag0.children = [ov0]
    frag1 = resolve.Node("fragment@1")
    ov1 = resolve.Node("__overlay__")
    ov1.props = [
        ("data-lanes", struct.pack(">2I", 1, 2)),
        ("clock-noncontinuous", b""),
        ("link-frequencies", struct.pack(">Q", 450000000)),
    ]
    frag1.children = [ov1]
    frag2 = resolve.Node("fragment@2")
    ov2 = resolve.Node("__overlay__")
    ov2.props = [
        ("data-lanes", struct.pack(">2I", 1, 2)),
        ("link-frequencies", struct.pack(">Q", 450000000)),
    ]
    frag2.children = [ov2]
    root.children = [frag0, frag1, frag2, fixups]
    return root


def vcm_tree():
    """A sensor overlay that also creates a lens VCM on the sensor's bus."""
    root = sensor_tree()
    fixups = root.child("__fixups__")
    fixups.set("cam_port_reg", fixups.get("cam_port_reg")
               + b"/fragment@5/__overlay__/camera-port-vcm@c:VDD-supply:0\0")
    fixups.props.append(("cam_port_i2c", b"/fragment@5:target:0\0"))
    vcm = resolve.Node("camera-port-vcm@c")
    vcm.props = [
        ("compatible", b"dongwoon,dw9817-vcm\0"),
        ("reg", struct.pack(">I", 0x0C)),
        ("VDD-supply", struct.pack(">I", 0xFFFFFFFF)),
    ]
    overlay = resolve.Node("__overlay__")
    overlay.children = [vcm]
    frag = resolve.Node("fragment@5")
    frag.children = [overlay]
    symbols = resolve.Node("__symbols__")
    symbols.props = [
        ("cam_port_vcm", b"/fragment@5/__overlay__/camera-port-vcm@c\0"),
    ]
    root.children[3:3] = [frag]
    root.children.append(symbols)
    return root


def port_blob(port, bus):
    """The parts of a port overlay that say which bus its sensor is on."""
    root = resolve.Node("")
    symbols = resolve.Node("__symbols__")
    symbols.props = [(
        f"cam_port{port}_sensor",
        f"/fragment@1/__overlay__/camera-port{port}\0".encode("ascii"),
    )]
    fixups = resolve.Node("__fixups__")
    fixups.props = [
        ("vicap", b"/fragment@10:target:0\0"),
        (bus, b"/fragment@1:target:0\0"),
    ]
    root.children = [symbols, fixups]
    return resolve.emit_fdt(root, [(0, 0)])


class ResolveTests(unittest.TestCase):
    def blob(self):
        return resolve.emit_fdt(sensor_tree(), [(0, 0)])

    def vcm_blob(self):
        return resolve.emit_fdt(vcm_tree(), [(0, 0)])

    def test_roundtrip_preserves_properties(self):
        root, rsv, _ = resolve.parse_fdt(self.blob())
        self.assertEqual(rsv, [(0, 0)])
        sensor = root.find("/fragment@0/__overlay__")
        self.assertEqual(sensor.get("compatible"), b"sony,imx708\0")
        self.assertEqual(sensor.get("reg"), struct.pack(">I", 0x1A))
        self.assertEqual(
            root.child("__fixups__").get("cam_port_reg").split(b"\0")[0],
            b"/fragment@0/__overlay__:vdig-supply:0",
        )

    def test_retarget_port_and_parameters(self):
        out = resolve.retarget_overlay(
            self.blob(),
            port=0,
            isp=0,
            four_lane=True,
            link_frequency=447000000,
            rotation=180,
            orientation=1,
        )
        root, _, _ = resolve.parse_fdt(out)
        fixups = root.child("__fixups__")
        names = [name for name, _ in fixups.props]
        self.assertIn("cam_port0_sensor", names)
        self.assertIn("cam_port0_reg", names)
        self.assertIn("cru", names)
        self.assertIn("isp0", names)
        self.assertIn("isp0_mmu", names)
        self.assertNotIn("cam_port_sensor", names)
        self.assertNotIn("cam_isp", names)
        reg = fixups.get("cam_port0_reg")
        self.assertIn(b"vana1-supply:4", reg)
        sensor = root.find("/fragment@0/__overlay__")
        self.assertEqual(sensor.get("rotation"), struct.pack(">I", 180))
        self.assertEqual(sensor.get("orientation"), struct.pack(">I", 1))
        lanes = struct.pack(">4I", 1, 2, 3, 4)
        self.assertEqual(root.find("/fragment@1/__overlay__").get("data-lanes"), lanes)
        self.assertEqual(root.find("/fragment@2/__overlay__").get("data-lanes"), lanes)
        link = struct.pack(">Q", 447000000)
        self.assertEqual(
            root.find("/fragment@1/__overlay__").get("link-frequencies"), link
        )
        self.assertEqual(
            root.find("/fragment@1/__overlay__").get("clock-noncontinuous"), b""
        )

    def test_clock_frequency_sets_assigned_clock_rates(self):
        out = resolve.retarget_overlay(
            self.blob(), port=0, isp=0, clock_frequency=37125000
        )
        root, _, _ = resolve.parse_fdt(out)
        sensor = root.find("/fragment@0/__overlay__")
        self.assertEqual(sensor.get("assigned-clock-rates"), struct.pack(">I", 37125000))

    def test_addr_sets_reg(self):
        out = resolve.retarget_overlay(self.blob(), port=0, isp=0, addr=0x37)
        root, _, _ = resolve.parse_fdt(out)
        sensor = root.find("/fragment@0/__overlay__")
        self.assertEqual(sensor.get("reg"), struct.pack(">I", 0x37))

    def test_addr_rejects_out_of_range(self):
        for bad in (0, 2, 0x78, 0x100):
            with self.assertRaises(resolve.FdtError):
                resolve.retarget_overlay(self.blob(), port=0, isp=0, addr=bad)

    def test_main_addr_parsing(self):
        with tempfile.TemporaryDirectory() as directory:
            src = Path(directory) / "sensor.dtbo"
            dst = Path(directory) / "resolved.dtbo"
            src.write_bytes(self.blob())
            for value, expected in (
                ("55", 55), ("055", 55), ("008", 8),
                ("003", 3), ("0119", 119),
                ("0x37", 55), ("0X37", 55),
                ("0o67", 55), ("0b110111", 55),
            ):
                with self.subTest(addr=value):
                    self.assertEqual(resolve.main([
                        str(src), str(dst), "--port", "0", "--isp", "0",
                        "--addr", value,
                    ]), 0)
                    root, _, _ = resolve.parse_fdt(dst.read_bytes())
                    sensor = root.find("/fragment@0/__overlay__")
                    self.assertEqual(sensor.get("reg"), struct.pack(">I", expected))

    def test_clock_frequency_rejects_zero(self):
        with self.assertRaises(resolve.FdtError):
            resolve.retarget_overlay(self.blob(), port=0, isp=0, clock_frequency=0)

    def test_unite_retargets_both_isps(self):
        out = resolve.retarget_overlay(self.blob(), port=1, unite=True)
        root, _, _ = resolve.parse_fdt(out)
        fixups = root.child("__fixups__")
        names = [name for name, _ in fixups.props]
        self.assertIn("isp_unite", names)
        self.assertIn("isp_unite_mmu", names)
        self.assertIn("cam_port1_sensor", names)
        self.assertNotIn("cam_isp", names)
        self.assertNotIn("cam_isp_mmu", names)
        self.assertNotIn("isp0", names)
        self.assertNotIn("isp1", names)


    def test_port1_leaves_unrelated_fixup(self):
        out = resolve.retarget_overlay(self.blob(), port=1, isp=1)
        root, _, _ = resolve.parse_fdt(out)
        fixups = root.child("__fixups__")
        self.assertIsNotNone(fixups.get("cam_port1_csi_ep"))
        self.assertIsNotNone(fixups.get("isp1"))
        self.assertIsNotNone(fixups.get("isp1_mmu"))
        self.assertIsNone(fixups.get("isp0"))
        self.assertIsNotNone(fixups.get("cru"))
        lanes = root.find("/fragment@1/__overlay__").get("data-lanes")
        self.assertEqual(lanes, struct.pack(">2I", 1, 2))


    def test_vcm_node_goes_on_the_ports_bus(self):
        out = resolve.retarget_overlay(
            self.vcm_blob(), port=1, isp=0, rotation=180, addr=0x1B,
            port_overlay=port_blob(1, "i2c4"),
        )
        root, _, _ = resolve.parse_fdt(out)
        fixups = root.child("__fixups__")
        self.assertEqual(fixups.get("i2c4"), b"/fragment@5:target:0\0")
        self.assertIsNone(fixups.get("cam_port_i2c"))
        self.assertIsNone(fixups.get("cam_port1_i2c"))
        self.assertIn(
            b"/fragment@5/__overlay__/camera-port1-vcm@c:VDD-supply:0",
            fixups.get("cam_port1_reg").split(b"\0"),
        )
        self.assertEqual(
            root.child("__symbols__").props,
            [("cam_port1_vcm", b"/fragment@5/__overlay__/camera-port1-vcm@c\0")],
        )
        # The VCM has a compatible too, but it is not the sensor.
        sensor = root.find("/fragment@0/__overlay__")
        vcm = root.find("/fragment@5/__overlay__/camera-port1-vcm@c")
        self.assertEqual(sensor.get("rotation"), struct.pack(">I", 180))
        self.assertEqual(sensor.get("reg"), struct.pack(">I", 0x1B))
        self.assertIsNone(vcm.get("rotation"))
        self.assertEqual(vcm.get("reg"), struct.pack(">I", 0x0C))

    def test_bus_fixup_merges_with_an_existing_one(self):
        tree = vcm_tree()
        tree.child("__fixups__").props.append(("i2c4", b"/fragment@6:target:0\0"))
        out = resolve.retarget_overlay(
            resolve.emit_fdt(tree, [(0, 0)]), port=1, isp=0,
            port_overlay=port_blob(1, "i2c4"),
        )
        root, _, _ = resolve.parse_fdt(out)
        self.assertEqual(
            [value for name, value in root.child("__fixups__").props if name == "i2c4"],
            [b"/fragment@6:target:0\0/fragment@5:target:0\0"],
        )

    def test_bus_errors(self):
        no_bus = resolve.parse_fdt(port_blob(1, "i2c4"))[0]
        no_bus.child("__fixups__").props = [("cru", b"/fragment@0:target:0\0")]
        for name, port_overlay in (
            ("missing", None),
            ("not a dtb", b"junk"),
            ("other port", port_blob(0, "i2c3")),
            ("no bus fixup", resolve.emit_fdt(no_bus, [(0, 0)])),
        ):
            with self.subTest(name), self.assertRaises(resolve.FdtError):
                resolve.retarget_overlay(self.vcm_blob(), port=1, isp=0,
                                         port_overlay=port_overlay)


if __name__ == "__main__":
    unittest.main()
