# Realtime voice API checks

The offline tests check that voice provider selection is routed through the
Realtime LLM factory and that the selected voice key comes from
`apikey.aiservice`.

Run offline checks with the Python standard library:

```sh
python3 -m unittest discover -s tests/realtime_voice -v
```

The optional Gemini Live integration test opens an authenticated WebSocket
session, waits for `setupComplete`, then sends the same audio message shape as
the firmware and an `audioStreamEnd` message. It uses four quiet 125 ms chunks
so it can check the wire format without recording a person. Run it from a
terminal where `GEMINI_API_KEY` is set. The key is sent in the HTTPS upgrade
header and is not printed or written to disk:

```sh
GEMINI_API_KEY="$GEMINI_API_KEY" python3 -m unittest discover -s tests/realtime_voice -v
```

The same live suite also sends a short `clientContent` text turn, then requires
Gemini to return audio parts and `turnComplete`. This checks the protocol path
used by pet / fall / battery remarks, schedules, and `/speak_now`; it does not prove that a
physical robot speaker or microphone is wired correctly.

Set `GEMINI_LIVE_MODEL` to test another Live API model. The default matches the
model currently used by the firmware.

## Gemini Live wire-format regression rule

Do not treat a setup handshake or the REST Vision test as proof that realtime
voice works. The integration test must keep matching the firmware's actual
stream:

- Raw mono PCM16 little-endian, 16,000 samples/second.
- 2,000 samples (4,000 bytes, about 125 ms) per audio chunk.
- JSON shape `realtimeInput.audio` with base64 `data` and
  `mimeType: "audio/pcm;rate=16000"`.
- Send `realtimeInput.audioStreamEnd: true` when capture ends.
- Setup must use the same `realtimeInputConfig.automaticActivityDetection`
  settings as the firmware.

The test uses the same field names, MIME type, chunk size, and end-of-stream
signal as `GeminiLive.cpp` and `RealtimeLLMBase.cpp`. Keep the source-contract
test and the live wire-format check together when changing microphone capture
or Gemini Live protocol code. The quiet-PCM live check verifies that Gemini
accepts the robot's packet format; it does not measure speech recognition or
the model's semantic answer quality.

For automatic turn-taking, keep `automaticActivityDetection.disabled` false.
The firmware must accept both text and binary WebSocket frames, process every
audio part in a model turn, and handle `turnComplete` even when that same frame
also contains the final audio chunk. A robot-side check still needs a person to
say a short phrase (for example “안녕?”), stop speaking, and confirm the answer
plays after the silence threshold.

Gemini TLS uses Google's published CA roots bundle in
`firmware/src/rootCA/rootCAgoogleGemini.h`. Google changes issuing CAs and
certificate types, so keep that bundle refreshed from `https://pki.goog/roots.pem`
and verify a live Gemini endpoint before shipping a firmware update.
