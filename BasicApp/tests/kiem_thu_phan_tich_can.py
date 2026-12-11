import importlib.util
from pathlib import Path
import tempfile
import unittest

path = Path(__file__).resolve().parents[1] / 'cong_cu/phan_tich_khoang_hut_can.py'
spec = importlib.util.spec_from_file_location('analysis', path)
analysis = importlib.util.module_from_spec(spec)
spec.loader.exec_module(analysis)


class AnalysisTest(unittest.TestCase):
    def test_standard_and_reserved_bits(self):
        decoded = analysis.decode_rx_buffer(bytes.fromhex('00 04 20 00 00 22 15 b9 00 00 00 00 00 00'))
        self.assertEqual(analysis.key(decoded), ('021', '00000000', 2, '15b9'))
        self.assertFalse(decoded['unimplemented_bits_nonzero'])
        raw = bytearray.fromhex('00 04 24 00 00 82 15 b9 00 00 00 00 00 00')
        self.assertTrue(analysis.decode_rx_buffer(raw)['unimplemented_bits_nonzero'])

    def test_extended_remote(self):
        sid, eid = 0x123, 0x2ABCD
        raw = bytes([0, sid >> 3, ((sid & 7) << 5) | 8 | (eid >> 16),
                     (eid >> 8) & 255, eid & 255, 0x40, 0, 0, 0, 0, 0, 0, 0, 0])
        decoded = analysis.decode_rx_buffer(raw)
        self.assertEqual(decoded['id'], f'{(sid << 18) | eid:03X}')
        self.assertEqual(decoded['flags'], 'C0000000')

    def test_remote_payload_is_not_data(self):
        left = {'id': '123', 'flags': '40000000', 'dlc': 8, 'payload': '00' * 8}
        right = dict(left, payload='ff' * 8)
        self.assertEqual(analysis.key(left), analysis.key(right))

    def test_timing_uses_kernel(self):
        frames = [{'id': '021', 'kernel_wall_ns': ms * 1000000, 'mono_ns': 0}
                  for ms in (0, 50, 650)]
        result = analysis.timing(frames)['021']
        self.assertEqual(result['maximum_gap_ms'], 600)
        self.assertEqual(result['gaps_over_350ms'], 1)
        self.assertEqual(result['nominal_empty_slots_between_frames'], 11)

    def test_spi_prefix_and_latched_error(self):
        line = ('irq-1 [000] 1.000000: spi_transfer_stop: spi0.0 a len=14 '
                'tx=[90-00] rx=[00-04-20-00-00-22-15-b9-00-00-00-00-00-00]\n')
        status = ('irq-1 [000] 1.000001: spi_transfer_stop: spi0.0 b len=4 '
                  'tx=[03-2c-00-00] rx=[00-00-80-00]\n')
        with tempfile.TemporaryDirectory() as folder:
            trace = Path(folder) / 'spi.txt'
            trace.write_text(line + status + line + status)
            result = analysis.trace_report(trace, [{'id': '021', 'dlc': 2, 'payload': '15b9'}])
            self.assertTrue(result['socket_is_exact_spi_prefix'])
            self.assertEqual(result['spi_rx_frames'], 2)
            self.assertEqual(result['MERRF_reads_with_latched_flag'], 2)
            self.assertEqual(result['unimplemented_bits_nonzero'], 0)

    def test_reset_and_configuration_trace(self):
        transfers = [(1, 'c0', '00'),
                     (2, '02-2a-01', '00-00-00'),
                     (3, '05-0f-e0-60', '00-00-00-00'),
                     (4, '03-0e-00-00', '00-00-80-87'),
                     (5, '03-2c-00-00', '00-00-c0-00')]
        with tempfile.TemporaryDirectory() as folder:
            trace = Path(folder) / 'spi.txt'
            trace.write_text(''.join(f'task [000] {t}.000000: spi_transfer_stop: '
                                     f'spi0.0 p len={len(tx.split("-"))} '
                                     f'tx=[{tx}] rx=[{rx}]\n' for t, tx, rx in transfers))
            result = analysis.trace_report(trace, [])
            self.assertEqual(result['host_SPI_RESET_commands'], [{'mono_s': 1.0, 'tx': 'c0'}])
            self.assertEqual(len(result['host_mode_or_timing_writes']), 2)
            self.assertEqual(result['CANSTAT_read_values'], {'80': 1})

    def test_busoff_reads_and_transmit_commands(self):
        transfers = [(1, '03-2c-00-00', '00-00-80-20'),
                     (2, '03-2c-00-00', '00-00-80-00'),
                     (3, '03-30-00', '00-00-20'),
                     (4, '05-40-ff-00', '00-00-00-00'),
                     (5, '40-04-20', '00-00-00'),
                     (6, '81', '00'),
                     (7, '41-20', '00-00'),
                     (8, '45-20', '00-00'),
                     (9, '46', '00'),
                     (10, '80', '00')]
        with tempfile.TemporaryDirectory() as folder:
            trace = Path(folder) / 'spi.txt'
            trace.write_text(''.join(f'task [000] {t}.000000: spi_transfer_stop: '
                                     f'spi0.0 p len={len(tx.split("-"))} '
                                     f'tx=[{tx}] rx=[{rx}]\n' for t, tx, rx in transfers))
            result = analysis.trace_report(trace, [])
            self.assertEqual(result['EFLG_TXBO_read_observations'],
                             [{'mono_s': 1.0, 'CANINTF': '80', 'EFLG': '20'}])
            self.assertEqual([x['mono_s'] for x in result['host_transmit_buffer_or_RTS_commands']],
                             [5.0, 6.0, 7.0, 8.0])


if __name__ == '__main__':
    unittest.main()
