# Firmware logic tests

Offline (host C++ compiler + Python standard library):

```sh
python3 -m unittest discover -s tests/firmware_logic -v
```

- `logic_tests.cpp` — compiled against `firmware/src/logic/*.h`, the same
  headers the firmware includes: easing (servo acceleration), speaking head
  motion, volume/brightness percent conversion, pitch safety clamp.
- `FunctionDeclarationTests` — compiles the real `json_Functions` initializer
  from `FunctionCall.cpp` with the `m5stack-cores3-realtime` defines
  (`REALTIME_API`, `ARDUINO_M5STACK_CORES3`), parses it as JSON and checks the
  tool list. A broken string literal there silently gives Gemini no tools.
- `WiringContractTests` — source checks for wiring that cannot run on the host
  (barge-in on the WebSocket task, brightness applied on the loop task, …).

Live (optional, `GEMINI_API_KEY` set): `test_live_tools.py` opens a Gemini Live
session with the firmware's real tool declarations and checks that Korean
requests ("소리 좀 줄여줘", "화면 밝기 50으로 해줘") call the volume/brightness
tools. The key is only sent in the WebSocket upgrade header.

Other suites: `tests/realtime_voice` (provider contracts + live Gemini audio),
`tests/vision_api`.
