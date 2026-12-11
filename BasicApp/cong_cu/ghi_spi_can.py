#!/usr/bin/env python3
"""Ghi trace SPI0.0 va CAN0 thu dong tren Pi; khong phat CAN hay doi cau hinh.

Can root de tao instance trace rieng; instance duoc xoa khi ket thuc.
Chi quan sat giao dich cua driver, khong truy cap MCP2515 bang lenh SPI rieng.
"""
import argparse
import errno
import json
import os
from pathlib import Path
import select
import signal
import socket
import struct
import time
import thu_thap_loi_can as probe

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--seconds', type=int, default=30)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
if not 1 <= args.seconds <= 300:
    parser.error('Use 1..300 seconds')
if os.geteuid() != 0:
    parser.error('Requires root for tracefs; no interface configuration will be changed')
args.output.mkdir(parents=True, exist_ok=False)
instance = Path('/sys/kernel/tracing/instances') / ('cluster_021_' + str(os.getpid()))
instance.mkdir()
stopped = False

def stop(*_args):
    global stopped
    stopped = True

signal.signal(signal.SIGINT, stop)
signal.signal(signal.SIGTERM, stop)

def put(name, value):
    (instance / name).write_text(str(value))

def stats():
    return {p.parent.name: p.read_text() for p in (instance / 'per_cpu').glob('cpu*/stats')}

tracefd = None
try:
    put('tracing_on', '0')
    put('current_tracer', 'nop')
    put('trace_clock', 'mono')
    put('buffer_size_kb', '4096')
    put('events/spi/spi_transfer_stop/filter', 'bus_num == 0 && chip_select == 0')
    put('events/spi/spi_transfer_stop/enable', '1')
    before = {'hardware': probe.hardware('can0'), 'snapshot': probe.sample('can0'),
              'trace_stats': stats(), 'wall_ns': time.time_ns(), 'mono_ns': time.monotonic_ns()}
    (args.output / 'before.json').write_text(json.dumps(before))
    tracefd = os.open(instance / 'trace_pipe', os.O_RDONLY | os.O_NONBLOCK)
    with socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW) as receiver, \
            (args.output / 'spi.txt').open('wb') as tracefile, \
            (args.output / 'frames.jsonl').open('w') as frames:
        receiver.setsockopt(socket.SOL_SOCKET, probe.SO_TIMESTAMPNS, 1)
        receiver.setsockopt(socket.SOL_SOCKET, probe.SO_RXQ_OVFL, 1)
        receiver.setsockopt(socket.SOL_CAN_RAW, socket.CAN_RAW_ERR_FILTER, struct.pack('=I', 0x1FFFFFFF))
        receiver.bind(('can0',))
        receiver.setblocking(False)
        put('tracing_on', '1')
        started = time.monotonic()
        print('TRACE_STARTED', args.output, flush=True)
        while not stopped and time.monotonic() - started < args.seconds:
            ready, _, _ = select.select([tracefd, receiver], [], [], 0.1)
            if tracefd in ready:
                try:
                    tracefile.write(os.read(tracefd, 262144))
                except BlockingIOError:
                    pass
            if receiver in ready:
                for _ in range(256):
                    try:
                        raw, ancillary, flags, _ = receiver.recvmsg(72, 128)
                    except BlockingIOError:
                        break
                    except OSError as error:
                        if error.errno != errno.ENETDOWN:
                            raise
                        # Lenh down/up doi chung khong duoc lam mat trace SPI.
                        # Socket van bind; tiep tuc nhan khi interface duoc up.
                        print('CAN_INTERFACE_DOWN_WAITING', flush=True)
                        time.sleep(0.1)
                        break
                    wall, mono = time.time_ns(), time.monotonic_ns()
                    row = probe.decode_frame(raw, ancillary, wall)
                    row.update(wall_ns=wall, mono_ns=mono, recv_flags=flags)
                    frames.write(json.dumps(row) + '\n')
        put('tracing_on', '0')
        # Bounded drain of the final trace records after tracing is disabled.
        for _ in range(128):
            try:
                chunk = os.read(tracefd, 262144)
                if not chunk:
                    break
                tracefile.write(chunk)
            except BlockingIOError:
                break
    after = {'hardware': probe.hardware('can0'), 'snapshot': probe.sample('can0'),
             'trace_stats': stats(), 'wall_ns': time.time_ns(), 'mono_ns': time.monotonic_ns()}
    (args.output / 'after.json').write_text(json.dumps(after))
    print('TRACE_FINISHED', args.output, flush=True)
finally:
    put('tracing_on', '0')
    put('events/spi/spi_transfer_stop/enable', '0')
    if tracefd is not None:
        os.close(tracefd)
    instance.rmdir()
