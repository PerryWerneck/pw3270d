#!/usr/bin/env python3

# SPDX-License-Identifier: LGPL-3.0-or-later

#
# Copyright (C) 2026 Perry Werneck <perry.werneck@gmail.com>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU Lesser General Public License as published
# by the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU Lesser General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
#

"""Create a pw3270 session and print websocket events as they arrive."""

import argparse
import base64
import hashlib
import json
import os
import secrets
import socket
import struct
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime, timezone

DEFAULT_HOST = "localhost"
DEFAULT_PORT = 8370
SESSION_PATH = "/pw3270/session"
WS_PATH = "/pw3270/ws"

OPCODES = {
    0x0: "continuation",
    0x1: "text",
    0x2: "binary",
    0x8: "close",
    0x9: "ping",
    0xA: "pong",
}


def log(message: str) -> None:
    stamp = datetime.now(timezone.utc).astimezone().strftime("%H:%M:%S.%f")[:-3]
    print(f"[{stamp}] {message}", flush=True)


def create_session(host: str, port: int) -> str:
    url = f"http://{host}:{port}{SESSION_PATH}"
    request = urllib.request.Request(
        url,
        method="POST",
        headers={"Accept": "application/json"},
    )
    log(f"POST {url}")

    try:
        with urllib.request.urlopen(request) as response:
            status = response.status
            body = response.read().decode("utf-8", errors="replace")
    except urllib.error.HTTPError as error:
        body = error.read().decode("utf-8", errors="replace")
        raise SystemExit(
            f"Failed to create session (HTTP {error.code}): {body.strip() or error.reason}"
        ) from error
    except urllib.error.URLError as error:
        raise SystemExit(f"Failed to reach {url}: {error.reason}") from error

    log(f"HTTP {status} {body.strip()}")

    try:
        payload = json.loads(body)
    except json.JSONDecodeError as error:
        raise SystemExit(f"Session response is not JSON: {error}") from error

    if not isinstance(payload, dict) or payload.get("status") != "success":
        detail = ""
        if isinstance(payload, dict):
            detail = payload.get("message") or ""
            data = payload.get("data")
            if isinstance(data, dict):
                detail = detail or data.get("message") or data.get("detail") or ""
        raise SystemExit(
            f"Failed to create session: {detail or body.strip() or 'unexpected response'}"
        )

    data = payload.get("data")
    uuid = data.get("uuid") if isinstance(data, dict) else None
    if not isinstance(uuid, str) or not uuid:
        raise SystemExit("Session create response missing uuid")

    log(f"Session uuid: {uuid}")
    return uuid


class WebSocket:
    def __init__(self, sock: socket.socket, pending: bytes = b""):
        self.sock = sock
        self.pending = bytearray(pending)

    def close(self) -> None:
        self.sock.close()

    def settimeout(self, timeout: float) -> None:
        self.sock.settimeout(timeout)

    def recv_exact(self, size: int) -> bytes:
        while len(self.pending) < size:
            chunk = self.sock.recv(max(4096, size - len(self.pending)))
            if not chunk:
                raise ConnectionError("websocket closed by peer")
            self.pending.extend(chunk)
        data = bytes(self.pending[:size])
        del self.pending[:size]
        return data

    def send_frame(self, opcode: int, payload: bytes = b"") -> None:
        header = bytearray()
        header.append(0x80 | (opcode & 0x0F))

        mask_bit = 0x80
        length = len(payload)
        if length < 126:
            header.append(mask_bit | length)
        elif length < 65536:
            header.append(mask_bit | 126)
            header.extend(struct.pack("!H", length))
        else:
            header.append(mask_bit | 127)
            header.extend(struct.pack("!Q", length))

        mask = os.urandom(4)
        header.extend(mask)
        masked = bytes(b ^ mask[i % 4] for i, b in enumerate(payload))
        self.sock.sendall(header + masked)

    def recv_frame(self) -> tuple[int, bool, bytes]:
        header = self.recv_exact(2)
        fin = bool(header[0] & 0x80)
        opcode = header[0] & 0x0F
        masked = bool(header[1] & 0x80)
        length = header[1] & 0x7F

        if length == 126:
            length = struct.unpack("!H", self.recv_exact(2))[0]
        elif length == 127:
            length = struct.unpack("!Q", self.recv_exact(8))[0]

        mask = self.recv_exact(4) if masked else b""
        payload = self.recv_exact(length) if length else b""
        if masked:
            payload = bytes(b ^ mask[i % 4] for i, b in enumerate(payload))

        return opcode, fin, payload


def format_payload(opcode: int, payload: bytes) -> str:
    if opcode == 0x1:
        try:
            text = payload.decode("utf-8")
        except UnicodeDecodeError:
            return repr(payload)
        try:
            parsed = json.loads(text)
        except json.JSONDecodeError:
            return text
        return json.dumps(parsed, ensure_ascii=False, indent=2)

    if opcode == 0x8:
        if len(payload) >= 2:
            code = struct.unpack("!H", payload[:2])[0]
            reason = payload[2:].decode("utf-8", errors="replace")
            return f"code={code} reason={reason!r}" if reason else f"code={code}"
        return "(empty close)"

    if not payload:
        return "(empty)"
    return payload.hex(" ")


def connect_websocket(host: str, port: int, uuid: str) -> WebSocket:
    path = f"{WS_PATH}/{uuid}"
    key = base64.b64encode(secrets.token_bytes(16)).decode("ascii")
    request = (
        f"GET {path} HTTP/1.1\r\n"
        f"Host: {host}:{port}\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {key}\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "\r\n"
    )

    log(f"Opening websocket ws://{host}:{port}{path}")
    sock = socket.create_connection((host, port))
    sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    sock.sendall(request.encode("ascii"))

    buffer = b""
    while b"\r\n\r\n" not in buffer:
        chunk = sock.recv(4096)
        if not chunk:
            sock.close()
            raise SystemExit("Websocket handshake closed before HTTP response")
        buffer += chunk

    header_bytes, remainder = buffer.split(b"\r\n\r\n", 1)
    status_line = header_bytes.split(b"\r\n", 1)[0].decode("ascii", errors="replace")
    if " 101 " not in status_line:
        sock.close()
        raise SystemExit(f"Websocket handshake failed: {status_line}")

    headers = {}
    for line in header_bytes.decode("iso-8859-1").split("\r\n")[1:]:
        if ":" in line:
            name, value = line.split(":", 1)
            headers[name.strip().lower()] = value.strip()

    expected = base64.b64encode(
        hashlib.sha1((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode("ascii")).digest()
    ).decode("ascii")
    accept = headers.get("sec-websocket-accept")
    if accept != expected:
        sock.close()
        raise SystemExit("Websocket handshake failed: invalid Sec-WebSocket-Accept")

    log("Websocket connected, waiting for events (Ctrl+C to stop)")
    return WebSocket(sock, remainder)


def listen(ws: WebSocket) -> None:
    fragments = bytearray()
    fragment_opcode = None

    while True:
        opcode, fin, payload = ws.recv_frame()
        name = OPCODES.get(opcode, f"opcode-{opcode:#x}")

        if opcode in (0x9, 0xA):
            if opcode == 0x9:
                ws.send_frame(0xA, payload)
            log(f"{name}: {format_payload(opcode, payload)}")
            continue

        if opcode == 0x8:
            log(f"close: {format_payload(opcode, payload)}")
            try:
                ws.send_frame(0x8, payload[:2] if len(payload) >= 2 else b"")
            except OSError:
                pass
            return

        if opcode == 0x0:
            if fragment_opcode is None:
                log("continuation without a start frame")
                continue
            fragments.extend(payload)
            if fin:
                log(f"{OPCODES.get(fragment_opcode, 'message')}: {format_payload(fragment_opcode, bytes(fragments))}")
                fragments.clear()
                fragment_opcode = None
            continue

        if not fin:
            fragment_opcode = opcode
            fragments = bytearray(payload)
            continue

        log(f"{name}: {format_payload(opcode, payload)}")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Create a pw3270 session and print websocket events."
    )
    parser.add_argument("--host", default=DEFAULT_HOST, help="HTTP/websocket host")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help="HTTP/websocket port")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    uuid = create_session(args.host, args.port)
    ws = connect_websocket(args.host, args.port, uuid)
    try:
        listen(ws)
    except KeyboardInterrupt:
        log("Interrupted, closing websocket")
        try:
            ws.send_frame(0x8, struct.pack("!H", 1000))
            ws.settimeout(1.0)
            time.sleep(0.05)
        except OSError:
            pass
    except ConnectionError as error:
        log(str(error))
        return 1
    finally:
        ws.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
