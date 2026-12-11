#!/usr/bin/env python3
"""Thong ke timestamp CAN va doi chieu voi SPI trace; khong cau hinh/phat CAN.

So slot 50 ms vang frame khong dong nghia da chung minh STM32 lam roi frame.
MERRF la co loi giu lai, khong phai bo dem so ban tin loi.
"""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
import statistics

PERIOD_MS = {'010': 50, '011': 50, '020': 50, '021': 50, '030': 100,
             '040': 100, '050': 100, '051': 100, '060': 100, '070': 50}
TRANSFER = re.compile(r'\s(\d+\.\d+): spi_transfer_stop:.*len=(\d+) '
                      r'tx=\[([^]]*)\] rx=\[([^]]*)\]')


def key(frame):
    flags = frame.get('flags', '00000000').upper()
    # RTR requests a data length but carries no data bytes; RX RAM may be stale.
    payload = '' if int(flags, 16) & 0x40000000 else frame['payload'].lower()
    return (frame['id'].upper(), flags, frame['dlc'], payload)


def read_frames(path):
    return [frame for frame in map(json.loads, Path(path).read_text().splitlines())
            if not frame.get('error') and 'invalid_size' not in frame]


def timing(frames):
    groups = defaultdict(list)
    for frame in frames:
        groups[frame['id'].upper()].append(frame)
    result = {}
    for can_id, group in sorted(groups.items()):
        use_kernel = all(f.get('kernel_wall_ns') is not None for f in group)
        field = 'kernel_wall_ns' if use_kernel else 'mono_ns'
        times = sorted(f[field] / 1e6 for f in group)
        gaps = [b - a for a, b in zip(times, times[1:])]
        period = PERIOD_MS.get(can_id)
        result[can_id] = {
            'frames': len(group), 'timestamp': field,
            'median_gap_ms': round(statistics.median(gaps), 3) if gaps else None,
            'maximum_gap_ms': round(max(gaps), 3) if gaps else None,
            'gaps_over_350ms': sum(gap > 350 for gap in gaps),
            'gaps_over_2000ms': sum(gap > 2000 for gap in gaps),
            'nominal_period_ms': period,
            'nominal_empty_slots_between_frames':
                sum(max(0, round(gap / period) - 1) for gap in gaps) if period else None,
        }
    return result


def decode_rx_buffer(raw):
    """MCP2515 full-duplex READ_RX_BUFFER: dummy, SIDH, SIDL, EID8, EID0, DLC, data."""
    if len(raw) != 14:
        raise ValueError('Expected all 14 SPI bytes')
    sidl = raw[2]
    can_id = (raw[1] << 3) | (sidl >> 5)
    extended = bool(sidl & 8)
    if extended:
        can_id = (can_id << 18) | ((sidl & 3) << 16) | (raw[3] << 8) | raw[4]
    remote = bool(raw[5] & 0x40) if extended else bool(sidl & 0x10)
    flags = (0x80000000 if extended else 0) | (0x40000000 if remote else 0)
    dlc = min(raw[5] & 15, 8)
    return {'id': f'{can_id:03X}', 'flags': f'{flags:08X}', 'dlc': dlc,
            'payload': raw[6:6 + dlc].hex(),
            # DLC bits 4/5 are RB0/RB1, not unimplemented bits; do not reject them.
            'unimplemented_bits_nonzero': bool((sidl & 4) or (raw[5] & 0x80))}


def trace_report(path, frames):
    sequence = []
    intf, eflg = Counter(), Counter()
    canstat = Counter()
    resets, configuration_writes = [], []
    txbo_reads, transmit_commands = [], []
    violations = 0
    for line in Path(path).read_text().splitlines():
        match = TRANSFER.search(line)
        if not match:
            continue
        _timestamp, _length, tx_hex, rx_hex = match.groups()
        tx = bytes.fromhex(tx_hex.replace('-', ' '))
        rx = bytes.fromhex(rx_hex.replace('-', ' '))
        if tx and tx[0] == 0xC0:
            resets.append({'mono_s': float(_timestamp), 'tx': tx.hex(' ')})
        if tx and (0x40 <= tx[0] <= 0x45 or 0x81 <= tx[0] <= 0x87):
            transmit_commands.append({'mono_s': float(_timestamp), 'tx': tx.hex(' ')})
        if len(tx) >= 3 and tx[0] in (0x02, 0x05) \
                and (tx[1] == 0x0F or 0x28 <= tx[1] <= 0x2B):
            configuration_writes.append({'mono_s': float(_timestamp), 'tx': tx.hex(' ')})
        if tx[:2] == b'\x03\x0e' and len(rx) >= 3:
            canstat[rx[2]] += 1
        if tx[:2] == b'\x03\x2c' and len(rx) >= 4:
            intf[rx[2]] += 1
            eflg[rx[3]] += 1
            if rx[3] & 0x20:
                txbo_reads.append({'mono_s': float(_timestamp),
                                   'CANINTF': f'{rx[2]:02X}', 'EFLG': f'{rx[3]:02X}'})
        if tx and tx[0] in (0x90, 0x94) and len(rx) == 14:
            decoded = decode_rx_buffer(rx)
            sequence.append(key(decoded))
            violations += decoded['unimplemented_bits_nonzero']
    socket_sequence = [key(f) for f in frames]
    common_prefix = 0
    for left, right in zip(sequence, socket_sequence):
        if left != right:
            break
        common_prefix += 1

    def differences(a, b):
        return [{'id': k[0], 'flags': k[1], 'dlc': k[2], 'payload': k[3], 'count': n}
                for k, n in sorted((Counter(a) - Counter(b)).items())]

    return {
        'spi_rx_frames': len(sequence), 'socket_frames': len(socket_sequence),
        'identical_ordered_prefix': common_prefix,
        'socket_is_exact_spi_prefix': len(socket_sequence) > 0
            and len(sequence) >= len(socket_sequence) and common_prefix == len(socket_sequence),
        'spi_only_full_capture': differences(sequence, socket_sequence),
        'socket_only_full_capture': differences(socket_sequence, sequence),
        'unimplemented_bits_nonzero': violations,
        'CANINTF_read_values': {f'{k:02X}': v for k, v in sorted(intf.items())},
        'EFLG_read_values': {f'{k:02X}': v for k, v in sorted(eflg.items())},
        'CANSTAT_read_values': {f'{k:02X}': v for k, v in sorted(canstat.items())},
        'EFLG_TXBO_read_observations': txbo_reads,
        'host_transmit_buffer_or_RTS_commands': transmit_commands,
        'TXBO_note': 'Latched-bit observations, not independent bus-off events. '
                     'Confirm register state and SPI signal integrity before attributing the cause.',
        'host_SPI_RESET_commands': resets,
        'host_mode_or_timing_writes': configuration_writes,
        'reset_note': 'These are intended host SPI bytes. No recorded C0 does not '
                      'exclude corruption on the wires, a supply disturbance or RESET pin assertion.',
        'MERRF_reads_with_latched_flag': sum(n for k, n in intf.items() if k & 0x80),
        'MERRF_note': 'Latched flag observations, not a count of fresh CAN errors.',
        'comparison_note': 'Extra SPI records at capture shutdown need boundary checks; '
                           'this comparison cannot validate electrical SPI signal integrity.',
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('frames', type=Path)
    parser.add_argument('--spi', type=Path)
    args = parser.parse_args()
    frames = read_frames(args.frames)
    report = {'per_id': timing(frames),
              'unexpected_ids': dict(Counter(f['id'] for f in frames if f['id'] not in PERIOD_MS)),
              'max_probe_socket_drops': max((f.get('probe_socket_drops') or 0 for f in frames), default=0)}
    if args.spi:
        report['spi'] = trace_report(args.spi, frames)
    print(json.dumps(report, indent=2, ensure_ascii=False))


if __name__ == '__main__':
    main()
