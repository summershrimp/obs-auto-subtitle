"""Run the OBS module smoke with a loopback-only fake FunASR endpoint."""

import base64
import hashlib
import json
import socketserver
import struct
import subprocess
import sys
import threading


class FunASR(socketserver.StreamRequestHandler):
    def handle(self):
        self.request.settimeout(8)
        request = self.rfile.readline()
        assert request.startswith(b"GET "), request
        headers = {}
        while (line := self.rfile.readline()).strip():
            name, value = line.split(b":", 1)
            headers[name.lower()] = value.strip()
        accept = base64.b64encode(hashlib.sha1(
            headers[b"sec-websocket-key"] + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
        ).digest())
        self.wfile.write(b"HTTP/1.1 101 Switching Protocols\r\n"
                         b"Upgrade: websocket\r\nConnection: Upgrade\r\n"
                         b"Sec-WebSocket-Accept: " + accept + b"\r\n\r\n")
        sent_transcript = False
        while header := self.rfile.read(2):
            opcode, length = header[0] & 0xf, header[1] & 0x7f
            assert header[1] & 0x80, "client frames must be masked"
            if length == 126:
                length, = struct.unpack(">H", self.rfile.read(2))
            elif length == 127:
                length, = struct.unpack(">Q", self.rfile.read(8))
            assert length <= 1024 * 1024
            mask = self.rfile.read(4)
            payload = bytes(value ^ mask[i % 4] for i, value in enumerate(self.rfile.read(length)))
            if opcode == 8:
                self.wfile.write(b"\x88\x00")
                break
            if opcode == 1:
                message = json.loads(payload)
                if message.get("is_speaking"):
                    assert message["mode"] == "2pass"
                    assert message["wav_format"] == "pcm"
                    assert message["audio_fs"] == 16000
                    self.server.configuration_seen.set()
            if opcode == 2 and not sent_transcript:
                assert self.server.configuration_seen.is_set()
                assert 0 < len(payload) <= 320 and len(payload) % 2 == 0
                samples = struct.unpack("<" + "h" * (len(payload) // 2), payload)
                assert any(7900 < value < 8500 for value in samples), samples
                self.server.audio_seen.set()
                # Send more than one result so startup frame scheduling cannot
                # race the first Text target resolution.
                transcript = json.dumps(
                    {"mode": "2pass-offline", "text": "OBS smoke test: 字幕"},
                    ensure_ascii=False,
                ).encode()
                self.wfile.write((bytes([0x81, len(transcript)]) + transcript) * 3)
                sent_transcript = True


class Server(socketserver.TCPServer):
    def handle_error(self, *_):
        self.failure = sys.exc_info()[1]


def main():
    with Server(("127.0.0.1", 0), FunASR) as server:
        server.configuration_seen = threading.Event()
        server.audio_seen = threading.Event()
        server.failure = None
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            endpoint = f"ws://127.0.0.1:{server.server_address[1]}/"
            subprocess.run([*sys.argv[1:], endpoint], check=True, timeout=20)
            assert not server.failure, server.failure
            assert server.audio_seen.is_set(), "mock did not receive OBS audio"
        finally:
            server.shutdown()
            thread.join()


if __name__ == "__main__":
    main()
