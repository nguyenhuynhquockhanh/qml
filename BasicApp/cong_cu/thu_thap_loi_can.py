#!/usr/bin/env python3
"""Thu bang chung doc lap voi BasicApp; chi nhan CAN, khong reset interface."""
import argparse
import json
import os
from pathlib import Path
import select
import signal
import socket
import struct
import subprocess
import tempfile
import time

SO_TIMESTAMPNS = getattr(socket, "SO_TIMESTAMPNS", 35)
SO_RXQ_OVFL = getattr(socket, "SO_RXQ_OVFL", 40)
CAN_ERR_FLAG = 0x20000000
COUNTERS = ("rx_packets", "rx_errors", "rx_dropped", "rx_over_errors",
            "rx_fifo_errors", "tx_packets", "tx_errors")


def read_text(path):
    try:
        return Path(path).read_text(errors="replace").strip()
    except OSError as error:
        return "unavailable: " + str(error)


def command(argv):
    try:
        result = subprocess.run(argv, capture_output=True, text=True, timeout=5)
        return {"exit": result.returncode, "stdout": result.stdout[-24000:],
                "stderr": result.stderr[-2000:]}
    except (OSError, subprocess.TimeoutExpired) as error:
        return {"error": str(error)}


def timestamp_and_drops(ancillary):
    timestamp_ns, drops = None, None
    for level, kind, value in ancillary:
        if level != socket.SOL_SOCKET:
            continue
        if kind == SO_TIMESTAMPNS and len(value) >= struct.calcsize("@ll"):
            seconds, nanoseconds = struct.unpack_from("@ll", value)
            timestamp_ns = seconds * 1_000_000_000 + nanoseconds
        elif kind == SO_RXQ_OVFL and len(value) >= 4:
            drops = struct.unpack_from("=I", value)[0]
    return timestamp_ns, drops


def decode_frame(data, ancillary, now_wall_ns):
    if len(data) != 16:
        return {"invalid_size": len(data), "raw": data.hex()}
    raw_id, length, payload = struct.unpack("=IB3x8s", data)
    kernel_ns, drops = timestamp_and_drops(ancillary)
    return {"id": f"{raw_id & 0x1FFFFFFF:03X}", "flags": f"{raw_id & 0xE0000000:08X}",
            "error": bool(raw_id & CAN_ERR_FLAG), "dlc": length,
            "payload": payload[:min(length, 8)].hex(), "kernel_wall_ns": kernel_ns,
            "queue_age_ms": None if kernel_ns is None else (now_wall_ns - kernel_ns) / 1e6,
            "probe_socket_drops": drops}


def thread_snapshot():
    result = {}
    for process in Path("/proc").glob("[0-9]*"):
        if read_text(process / "comm") != "BasicApp":
            continue
        threads = []
        try:
            for task in (process / "task").iterdir():
                fields = read_text(task / "stat").rsplit(")", 1)[-1].split()
                threads.append({"tid": task.name, "name": read_text(task / "comm"),
                                "stat": fields, "wchan": read_text(task / "wchan")})
        except OSError:
            pass
        result[process.name] = threads
    return result


def irq_counts(text, device):
    result = {}
    for line in text.splitlines():
        if device not in line.split() or ":" not in line:
            continue
        number, fields = line.split(":", 1)
        counts = []
        for field in fields.split():
            if not field.isdigit():
                break
            counts.append(int(field))
        if counts:
            result[number.strip()] = sum(counts)
    return result


def sample(interface):
    base = Path("/sys/class/net") / interface
    counters = {}
    for name in COUNTERS:
        value = read_text(base / "statistics" / name)
        counters[name] = int(value) if value.isdigit() else value
    interrupts = read_text("/proc/interrupts")
    return {"wall_ns": time.time_ns(), "mono_ns": time.monotonic_ns(),
            "counters": counters, "operstate": read_text(base / "operstate"),
            "interrupts": interrupts, "spi_irq_counts": irq_counts(interrupts, (base / "device").resolve().name),
            "threads": thread_snapshot()}


def progress(before, after):
    return {key: after[key] - before[key] for key in COUNTERS
            if isinstance(before.get(key), int) and isinstance(after.get(key), int)}


def hardware(interface):
    base = Path("/sys/class/net") / interface / "device"
    properties = {}
    for name in ("compatible", "spi-max-frequency", "interrupts", "clocks", "reg"):
        path = base / "of_node" / name
        try:
            raw = path.read_bytes()
            properties[name] = {"hex": raw.hex(), "u32_be":
                                list(struct.unpack(">" + "I" * (len(raw) // 4), raw))
                                if len(raw) % 4 == 0 else []}
        except OSError as error:
            properties[name] = {"error": str(error)}
    boot = {}
    for path in ("/boot/config.txt", "/boot/firmware/config.txt"):
        boot[path] = [line for line in read_text(path).splitlines()
                      if line.startswith(("[", "dtoverlay=", "dtparam=", "include ",
                                          "core_freq=", "force_turbo="))]
    interrupt_cells = properties.get("interrupts", {}).get("u32_be", [])
    gpio = (command(["pinctrl", "get", str(interrupt_cells[0])])
            if interrupt_cells and 0 <= interrupt_cells[0] <= 53 else {})
    return {"model": read_text("/proc/device-tree/model"), "kernel": os.uname().release,
            "device": str(base.resolve()), "driver": str((base / "driver").resolve()),
            "device_tree": properties, "boot_config": boot, "interrupt_gpio": gpio,
            "ip": command(["ip", "-details", "-statistics", "link", "show", "dev", interface]),
            "power": command(["vcgencmd", "get_throttled"]),
            "kernel_log": command(["dmesg", "--ctime"]),
            "can_core": {name: read_text("/proc/net/can/" + name)
                         for name in ("stats", "rcvlist_all", "rcvlist_fil", "rcvlist_err")}}


def run(interface, seconds, output):
    output.mkdir(parents=True, exist_ok=True)
    stopped = False

    def stop(_signal, _frame):
        nonlocal stopped
        stopped = True

    signal.signal(signal.SIGINT, stop)
    signal.signal(signal.SIGTERM, stop)
    with (output / "frames.jsonl").open("x") as frames, (output / "timeline.jsonl").open("x") as timeline:
        def emit(kind, **data):
            timeline.write(json.dumps({"event": kind, "wall_ns": time.time_ns(),
                                       "mono_ns": time.monotonic_ns(), **data}) + "\n")
            timeline.flush()

        emit("baseline", hardware=hardware(interface), snapshot=sample(interface))
        with socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW) as receiver:
            for name, option, value in (
                    ("timestamp_ns", SO_TIMESTAMPNS, 1), ("probe_queue_drops", SO_RXQ_OVFL, 1)):
                try:
                    receiver.setsockopt(socket.SOL_SOCKET, option, value)
                    emit("socket_option", name=name, enabled=True)
                except OSError as error:
                    emit("socket_option", name=name, enabled=False, reason=str(error))
            try:
                receiver.setsockopt(socket.SOL_CAN_RAW, socket.CAN_RAW_ERR_FILTER, struct.pack("=I", 0x1FFFFFFF))
            except OSError as error:
                emit("error_subscription_unavailable", reason=str(error))
            receiver.bind((interface,))
            receiver.setblocking(False)
            start = last_data = last_sample = time.monotonic()
            gap_since, received, errors = None, 0, 0
            last_by_id = {}
            previous = sample(interface)
            print("Dang ghi chi doc tai:", output, flush=True)
            print("Giu nguyen luc loi; Ctrl+C de chot log. Cong cu khong down/up hay phat CAN.", flush=True)
            while not stopped and time.monotonic() - start < seconds:
                try:
                    ready, _, _ = select.select([receiver], [], [], 0.1)
                    # Bounded drain: khong de flood lam mat nhip ghi IRQ/counters.
                    for _ in range(256 if ready else 0):
                        try:
                            data, ancillary, flags, _addr = receiver.recvmsg(72, 128)
                        except BlockingIOError:
                            break
                        wall, mono = time.time_ns(), time.monotonic_ns()
                        frame = decode_frame(data, ancillary, wall)
                        frame.update(wall_ns=wall, mono_ns=mono, recv_flags=flags)
                        frames.write(json.dumps(frame) + "\n")
                        if frame.get("error"):
                            errors += 1
                        elif "invalid_size" not in frame:
                            received += 1
                            last_data = time.monotonic()
                            last_by_id[frame["id"]] = {"mono_ns": mono, "payload": frame["payload"]}
                except OSError as error:
                    emit("receive_error", errno=error.errno, reason=str(error), hardware=hardware(interface))
                    break
                now = time.monotonic()
                if now - last_sample >= 1:
                    current = sample(interface)
                    emit("sample", independent_data_frames=received, independent_error_frames=errors,
                         last_by_id=last_by_id, rx_gap_ms=round((now - last_data) * 1000),
                         irq_deltas={key: value - previous["spi_irq_counts"][key]
                                     for key, value in current["spi_irq_counts"].items()
                                     if key in previous["spi_irq_counts"]},
                         deltas=progress(previous["counters"], current["counters"]), snapshot=current)
                    frames.flush()
                    previous, last_sample = current, now
                if now - last_data >= 2 and gap_since is None:
                    gap_since = now
                    emit("independent_rx_gap", data_seen=received, hardware=hardware(interface))
                    print("Bo nhan doc lap cung mat data >=2s; da chup IRQ, SPI, kernel va trang thai CAN.", flush=True)
                elif gap_since is not None and now - last_data < 2:
                    emit("independent_rx_resumed", gap_seconds=now - gap_since)
                    gap_since = None
                if gap_since is not None and now - gap_since >= 15:
                    break
        emit("final", hardware=hardware(interface), snapshot=sample(interface))
    print("Da chot bang chung:", output, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--interface", default="can0")
    parser.add_argument("--seconds", type=int, default=600)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if not 1 <= args.seconds <= 86400:
        parser.error("seconds must be 1..86400")
    if not args.interface or len(args.interface) > 15 or "/" in args.interface:
        parser.error("invalid interface name")
    output = args.output or Path(tempfile.mkdtemp(prefix="cluster-can-"))
    try:
        run(args.interface, args.seconds, output)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Khong the thu thap: {error}; log da ghi tai {output}\n")


if __name__ == "__main__":
    main()
