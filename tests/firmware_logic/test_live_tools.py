"""Optional live check (needs GEMINI_API_KEY): Gemini Live, given the firmware's
real tool declarations, calls the new volume/brightness tools for Korean
requests. Run: python3 -m unittest discover -s tests/firmware_logic -v
"""
import json
import os
import sys
import time
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "realtime_voice"))
sys.path.insert(0, str(HERE))
import test_gemini_live as live  # noqa: E402
from test_firmware_logic import CXX, function_declarations  # noqa: E402


def open_session_with_tools(api_key, model, tools, instruction):
    sock = live.open_live_session(api_key, model, tools=tools, instruction=instruction)
    return sock


def first_tool_calls(sock, text, timeout=40):
    live.send_frame(sock, 1, json.dumps(live.robot_text_turn_message(text)).encode("utf-8"))
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        opcode, payload = live.receive_frame(sock)
        if opcode == 9:
            live.send_frame(sock, 10, payload)
        elif opcode == 8:
            raise AssertionError("Gemini Live closed")
        elif opcode in (1, 2):
            msg = json.loads(payload.decode("utf-8"))
            if "error" in msg:
                raise AssertionError(str(msg["error"]))
            calls = msg.get("toolCall", {}).get("functionCalls", [])
            if calls:
                return calls
            if msg.get("serverContent", {}).get("turnComplete"):
                return []
    return []


@unittest.skipUnless(os.environ.get("GEMINI_API_KEY") and CXX, "Set GEMINI_API_KEY to run the live tool check")
class LiveToolTests(unittest.TestCase):
    def _calls_for(self, text):
        tools = function_declarations(("REALTIME_API", "ARDUINO_M5STACK_CORES3"))
        model = os.environ.get("GEMINI_LIVE_MODEL", live.DEFAULT_MODEL)
        sock = live.open_live_session(os.environ["GEMINI_API_KEY"], model, tools=tools,
                                      instruction="너는 스택짱. 한국어로 짧게 대답해.")
        try:
            names = []
            calls = []
            for step in range(4):                    # follow expression -> get_* -> set_* chains
                calls = first_tool_calls(sock, text) if step == 0 else first_tool_calls_after(sock, calls)
                if not calls:
                    break
                names += [c["name"] for c in calls]
                if any(n.startswith("set_") and n != "set_avatar_expression" for n in names):
                    break
            return names
        finally:
            live.close_live_session(sock)

    def test_volume_request_uses_volume_tools(self):
        names = self._calls_for("소리 좀 줄여줘.")
        self.assertTrue({"get_volume", "set_volume"} & set(names), names)

    def test_brightness_request_uses_brightness_tools(self):
        names = self._calls_for("화면 밝기 50으로 해줘.")
        self.assertIn("set_brightness", names)


def first_tool_calls_after(sock, calls, timeout=40):
    """Answer the previous calls like the firmware would, then read the next calls."""
    responses = []
    for c in calls:
        if c["name"] == "get_volume":
            result = '{"volume_percent":47}'
        elif c["name"] == "get_brightness":
            result = '{"brightness_percent":69}'
        else:
            result = "{}"
        responses.append({"name": c["name"], "id": c.get("id", ""), "response": {"result": result}})
    live.send_frame(sock, 1, json.dumps({"toolResponse": {"functionResponses": responses}}).encode("utf-8"))
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        opcode, payload = live.receive_frame(sock)
        if opcode == 9:
            live.send_frame(sock, 10, payload)
        elif opcode in (1, 2):
            msg = json.loads(payload.decode("utf-8"))
            calls2 = msg.get("toolCall", {}).get("functionCalls", [])
            if calls2:
                return calls2
            if msg.get("serverContent", {}).get("turnComplete"):
                return []
    return []


if __name__ == "__main__":
    unittest.main()
