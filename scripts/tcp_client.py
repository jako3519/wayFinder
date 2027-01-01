#!/usr/bin/env python3
"""Send a GPX route to the simulator over the TCP fallback and print ride samples."""

from __future__ import annotations

import argparse
import socket
import struct
import time
from pathlib import Path

MAGIC = b"BC"
VERSION = 1


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def crc32(data: bytes) -> int:
    crc = 0xFFFFFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xEDB88320 if crc & 1 else crc >> 1
    return crc ^ 0xFFFFFFFF


def encode(msg_type: int, seq: int, payload: bytes, flags: int = 0) -> bytes:
    header = MAGIC + bytes([VERSION, msg_type]) + struct.pack("<H", seq) + bytes([flags]) + struct.pack("<H", len(payload))
    body = header + payload
    return body + struct.pack("<H", crc16(body))


class Client:
    def __init__(self, host: str, port: int):
        self.sock = socket.create_connection((host, port), timeout=5)
        self.sock.settimeout(4)
        self.seq = 1
        self.buf = bytearray()

    def send(self, msg_type: int, payload: bytes = b"") -> None:
        self.sock.sendall(encode(msg_type, self.seq, payload))
        self.seq += 1

    def recv_frame(self) -> tuple[int, bytes]:
        while True:
            if len(self.buf) >= 11 and self.buf[0:2] == MAGIC:
                length = struct.unpack_from("<H", self.buf, 7)[0]
                need = 9 + length + 2
                if len(self.buf) >= need:
                    frame = bytes(self.buf[:need])
                    del self.buf[:need]
                    return frame[3], frame[9 : 9 + length]
            chunk = self.sock.recv(1024)
            if not chunk:
                raise RuntimeError("simulator closed the connection")
            self.buf.extend(chunk)

    def wait_ack(self) -> None:
        deadline = time.time() + 4
        while time.time() < deadline:
            msg_type, payload = self.recv_frame()
            if msg_type == 0x04:
                if payload[0] != 0:
                    raise RuntimeError(f"route ACK status {payload[0]}")
                return
        raise RuntimeError("no route ACK")


def send_route(client: Client, gpx: bytes) -> None:
    begin = struct.pack("<III", 1, len(gpx), crc32(gpx)) + bytes([0])
    client.send(0x01, begin)
    client.wait_ack()
    offset = 0
    while offset < len(gpx):
        chunk = gpx[offset : offset + 360]
        client.send(0x02, struct.pack("<I", offset) + chunk)
        client.wait_ack()
        offset += len(chunk)
    client.send(0x03)
    client.wait_ack()
    client.send(0x20, bytes([1]))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=8765)
    ap.add_argument("--gpx", default="data/aarhus.gpx")
    ap.add_argument("--seconds", type=float, default=3)
    args = ap.parse_args()

    client = Client(args.host, args.port)
    send_route(client, Path(args.gpx).read_bytes())
    print("Route accepted")
    end = time.time() + args.seconds
    samples = 0
    client.sock.settimeout(1)
    while time.time() < end:
        try:
            msg_type, payload = client.recv_frame()
        except socket.timeout:
            continue
        if msg_type == 0x10 and len(payload) >= 22:
            speed = struct.unpack_from("<H", payload, 0)[0] / 10
            dist = struct.unpack_from("<I", payload, 2)[0]
            print(f"ride {speed:.1f} km/h  {dist} m")
            samples += 1
    if samples == 0:
        raise SystemExit("no ride samples received")
    print(f"Received {samples} ride samples")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
