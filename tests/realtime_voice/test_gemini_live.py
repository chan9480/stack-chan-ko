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
ROBOT_PCM_RATE = 16000
ROBOT_PCM_SAMPLES_PER_CHUNK = 2000
ROBOT_PCM_CHUNK_BYTES = ROBOT_PCM_SAMPLES_PER_CHUNK * 2
ROBOT_PCM_MIME_TYPE = "audio/pcm;rate=16000"


def robot_audio_message(pcm_chunk):
    """Build one audio message with the same format as GeminiLive.cpp."""
    if len(pcm_chunk) != ROBOT_PCM_CHUNK_BYTES:
        raise ValueError("robot audio chunks must contain 2000 PCM16 samples")
    return {
        "realtimeInput": {
            "audio": {
                "data": base64.b64encode(pcm_chunk).decode("ascii"),
                "mimeType": ROBOT_PCM_MIME_TYPE,
            }
        }
    }


def send_robot_audio_chunk(sock, pcm_chunk):
    send_frame(sock, 1, json.dumps(robot_audio_message(pcm_chunk)).encode("utf-8"))


def robot_text_turn_message(text):
    """Build the proactive text turn GeminiLive should send for shared triggers."""
    return {
        "clientContent": {
            "turns": [{"role": "user", "parts": [{"text": text}]}],
            "turnComplete": True,
        }
    }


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


def open_live_session(api_key, model, tools=None, instruction=None):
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
            "generationConfig": {
                "responseModalities": ["AUDIO"],
                "thinkingConfig": {"thinkingBudget": 0},
            },
            "realtimeInputConfig": {
                "automaticActivityDetection": {
                    "disabled": False,
                    "prefixPaddingMs": 200,
                    "silenceDurationMs": 800,
                }
            },
            "contextWindowCompression": {"slidingWindow": {}},
            "sessionResumption": {},
            "tools": [{"functionDeclarations": tools or []}] + ([] if tools else [{"googleSearch": {}}]),
            "systemInstruction": {
                "parts": [{"text": instruction or "You are an AI robot named Stack-chan. Please speak in Japanese."}],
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
                    return sock
                if "error" in message:
                    error = message["error"]
                    raise AssertionError("Gemini Live setup failed: " + str(error.get("message", error)))
        raise AssertionError("Gemini Live did not send setupComplete within 30 seconds")
    except Exception:
        sock.close()
        raise


def close_live_session(sock):
    try:
        send_frame(sock, 8, b"")
    except OSError:
        pass
    sock.close()


class GeminiLiveIntegrationTests(unittest.TestCase):
    @unittest.skipUnless(os.environ.get("GEMINI_API_KEY"), "Set GEMINI_API_KEY to run the Gemini Live voice check")
    def test_gemini_live_accepts_robot_format_audio_and_end_signal(self):
        model = os.environ.get("GEMINI_LIVE_MODEL", DEFAULT_MODEL)
        sock = open_live_session(os.environ["GEMINI_API_KEY"], model)
        # Stack-chan sends 2000 mono PCM16 samples (125 ms) per 16 kHz chunk.
        # Quiet PCM exercises the exact payload shape without recording a person.
        pcm_chunk = b"\x00\x00" * ROBOT_PCM_SAMPLES_PER_CHUNK
        try:
            for _ in range(4):
                send_robot_audio_chunk(sock, pcm_chunk)
                time.sleep(0.125)
            end_message = {"realtimeInput": {"audioStreamEnd": True}}
            send_frame(sock, 1, json.dumps(end_message).encode("utf-8"))

            # Silence does not have to produce a model answer. It must be accepted
            # as realtime PCM without a protocol error or server-side disconnect.
            sock.settimeout(5)
            try:
                while True:
                    opcode, payload = receive_frame(sock)
                    if opcode == 9:
                        send_frame(sock, 10, payload)
                    elif opcode == 8:
                        self.fail("Gemini Live closed after robot-format PCM input")
                    elif opcode in (1, 2):
                        message = json.loads(payload.decode("utf-8"))
                        if "error" in message:
                            self.fail("Gemini Live rejected robot-format PCM input")
            except socket.timeout:
                pass
        finally:
            close_live_session(sock)

    @unittest.skipUnless(os.environ.get("GEMINI_API_KEY"), "Set GEMINI_API_KEY to run the Gemini Live voice check")
    def test_gemini_live_text_turn_returns_speakable_audio(self):
        model = os.environ.get("GEMINI_LIVE_MODEL", DEFAULT_MODEL)
        sock = open_live_session(os.environ["GEMINI_API_KEY"], model)
        try:
            send_frame(
                sock,
                1,
                json.dumps(robot_text_turn_message("안녕? 짧게 한국어 음성으로 대답해줘." )).encode("utf-8"),
            )
            deadline = time.monotonic() + 45
            received_audio = False
            completed = False
            while time.monotonic() < deadline and not completed:
                opcode, payload = receive_frame(sock)
                if opcode == 9:
                    send_frame(sock, 10, payload)
                elif opcode == 8:
                    self.fail("Gemini Live closed before completing the text turn")
                elif opcode in (1, 2):
                    message = json.loads(payload.decode("utf-8"))
                    if "error" in message:
                        self.fail("Gemini Live rejected clientContent: " + str(message["error"]))
                    server = message.get("serverContent", {})
                    for part in server.get("modelTurn", {}).get("parts", []):
                        if part.get("inlineData", {}).get("data"):
                            received_audio = True
                    completed = bool(server.get("turnComplete"))
            self.assertTrue(completed, "Gemini Live did not finish the requested voice turn")
            self.assertTrue(received_audio, "Gemini Live completed without speakable audio")
        finally:
            close_live_session(sock)


if __name__ == "__main__":
    unittest.main()
