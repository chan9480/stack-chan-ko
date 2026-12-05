import base64
import hashlib
import json
import os
import socket
import ssl
import struct
import time
import unittest


HOST = "generativelanguage.googleapis.com"
PATH = "/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent"
WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
DEFAULT_MODEL = "gemini-2.5-flash-native-audio-preview-12-2025"


def recv_exact(sock, size):
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise ConnectionError("Gemini Live closed the connection")
        data.extend(chunk)
    return bytes(data)


def receive_frame(sock):
    first, second = recv_exact(sock, 2)
    opcode = first & 0x0F
    length = second & 0x7F
    if length == 126:
        length = struct.unpack("!H", recv_exact(sock, 2))[0]
    elif length == 127:
        length = struct.unpack("!Q", recv_exact(sock, 8))[0]
    mask = recv_exact(sock, 4) if second & 0x80 else None
    payload = recv_exact(sock, length)
    if mask:
        payload = bytes(byte ^ mask[i % 4] for i, byte in enumerate(payload))
    return opcode, payload


def send_frame(sock, opcode, payload):
    mask = os.urandom(4)
    length = len(payload)
    header = bytearray([0x80 | opcode])
    if length < 126:
        header.append(0x80 | length)
    elif length <= 0xFFFF:
        header.append(0x80 | 126)
        header.extend(struct.pack("!H", length))
    else:
        header.append(0x80 | 127)
        header.extend(struct.pack("!Q", length))
    header.extend(mask)
    masked = bytes(byte ^ mask[i % 4] for i, byte in enumerate(payload))
    sock.sendall(bytes(header) + masked)


def open_live_session(api_key, model):
    raw = socket.create_connection((HOST, 443), timeout=20)
    sock = ssl.create_default_context().wrap_socket(raw, server_hostname=HOST)
    sock.settimeout(20)
    client_key = base64.b64encode(os.urandom(16)).decode("ascii")
    request = (
        "GET " + PATH + " HTTP/1.1\r\n"
        "Host: " + HOST + "\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Key: " + client_key + "\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "x-goog-api-key: " + api_key + "\r\n\r\n"
    )
    sock.sendall(request.encode("ascii"))
    response = bytearray()
    while not response.endswith(b"\r\n\r\n") and len(response) < 16384:
        response.extend(recv_exact(sock, 1))
    lines = response.decode("latin-1").split("\r\n")
    if not lines or " 101 " not in (lines[0] + " "):
        sock.close()
        raise AssertionError("Gemini Live WebSocket handshake failed: " + (lines[0] if lines else "no response"))
    headers = {}
    for line in lines[1:]:
        if ":" in line:
            name, value = line.split(":", 1)
            headers[name.strip().lower()] = value.strip()
    expected = base64.b64encode(hashlib.sha1((client_key + WS_GUID).encode("ascii")).digest()).decode("ascii")
    if headers.get("sec-websocket-accept") != expected:
        sock.close()
        raise AssertionError("Gemini Live returned an invalid WebSocket accept header")

    setup = {
        "setup": {
            "model": "models/" + model,
            "generationConfig": {"responseModalities": ["AUDIO"]},
            "realtimeInputConfig": {
                "automaticActivityDetection": {
                    "disabled": False,
                    "prefixPaddingMs": 200,
                    "silenceDurationMs": 800,
                }
            },
            "tools": [{"functionDeclarations": []}, {"googleSearch": {}}],
            "systemInstruction": {
                "parts": [{"text": "You are an AI robot named Stack-chan. Please speak in Japanese."}],
                "role": "user",
            },
        }
    }
    send_frame(sock, 1, json.dumps(setup).encode("utf-8"))
    deadline = time.monotonic() + 30
    try:
        while time.monotonic() < deadline:
            opcode, payload = receive_frame(sock)
            if opcode == 9:
                send_frame(sock, 10, payload)
            elif opcode == 8:
                raise AssertionError("Gemini Live closed before setup completed")
            elif opcode in (1, 2):
                # The Live endpoint can deliver JSON messages in either text
                # or binary WebSocket frames; firmware handles both.
                message = json.loads(payload.decode("utf-8"))
                if "setupComplete" in message:
                    return
                if "error" in message:
                    error = message["error"]
                    raise AssertionError("Gemini Live setup failed: " + str(error.get("message", error)))
        raise AssertionError("Gemini Live did not send setupComplete within 30 seconds")
    finally:
        try:
            send_frame(sock, 8, b"")
        except OSError:
            pass
        sock.close()


class GeminiLiveIntegrationTests(unittest.TestCase):
    @unittest.skipUnless(os.environ.get("GEMINI_API_KEY"), "Set GEMINI_API_KEY to run the Gemini Live voice check")
    def test_gemini_live_accepts_key_and_completes_voice_setup(self):
        model = os.environ.get("GEMINI_LIVE_MODEL", DEFAULT_MODEL)
        open_live_session(os.environ["GEMINI_API_KEY"], model)


if __name__ == "__main__":
    unittest.main()
