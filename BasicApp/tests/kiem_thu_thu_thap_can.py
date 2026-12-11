"""Kiem thu parser bang chung; khong can socket CAN hay quyen root."""
import importlib.util
from pathlib import Path
import socket
import struct
import sys
import unittest

sys.dont_write_bytecode = True
script = Path(__file__).resolve().parents[1] / "cong_cu" / "thu_thap_loi_can.py"
spec = importlib.util.spec_from_file_location("capture_can", script)
capture = importlib.util.module_from_spec(spec)
spec.loader.exec_module(capture)


class CaptureTests(unittest.TestCase):
    def test_wire_payload_and_kernel_age(self):
        raw = struct.pack("=IB3x8s", 0x021, 2, bytes.fromhex("094E000000000000"))
        ancillary = [(socket.SOL_SOCKET, capture.SO_TIMESTAMPNS, struct.pack("@ll", 10, 100_000_000)),
                     (socket.SOL_SOCKET, capture.SO_RXQ_OVFL, struct.pack("=I", 7))]
        frame = capture.decode_frame(raw, ancillary, 10_120_000_000)
        self.assertEqual(frame["id"], "021")
        self.assertEqual(frame["payload"], "094e")
        self.assertEqual(frame["queue_age_ms"], 20)
        self.assertEqual(frame["probe_socket_drops"], 7)
        self.assertFalse(frame["error"])

    def test_missing_timestamp_is_not_zero_age(self):
        raw = struct.pack("=IB3x8s", 0x070, 8, bytes.fromhex("001C3A0600404007"))
        self.assertIsNone(capture.decode_frame(raw, [], 10)["queue_age_ms"])

    def test_error_frames_are_not_data(self):
        raw = struct.pack("=IB3x8s", capture.CAN_ERR_FLAG | 0x40, 8, b"\0" * 8)
        self.assertTrue(capture.decode_frame(raw, [], 10)["error"])

    def test_truncated_and_bad_length(self):
        self.assertEqual(capture.decode_frame(b"short", [], 0)["invalid_size"], 5)
        raw = struct.pack("=IB3x8s", 0x021, 255, b"12345678")
        self.assertEqual(len(capture.decode_frame(raw, [], 0)["payload"]), 16)

    def test_reset_and_unavailable_counters_are_visible(self):
        delta = capture.progress({"rx_packets": 100, "rx_errors": "unavailable", "tx_packets": 0},
                                 {"rx_packets": 3, "rx_errors": 1, "tx_packets": 0})
        self.assertEqual(delta, {"rx_packets": -97, "tx_packets": 0})

    def test_irq_counts_sum_cpu_columns_only(self):
        text = "59: 1000 20 30 40 pinctrl-bcm2835 25 Level spi0.0\n57: 9 0 0 0 GICv2 158 Level fe204000.spi"
        self.assertEqual(capture.irq_counts(text, "spi0.0"), {"59": 1090})
        self.assertEqual(capture.irq_counts(text, "spi0.1"), {})


if __name__ == "__main__":
    unittest.main()
