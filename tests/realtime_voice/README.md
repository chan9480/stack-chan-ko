# Realtime voice API checks

The offline tests check that voice provider selection is routed through the
Realtime LLM factory and that the selected voice key comes from
`apikey.aiservice`.

Run offline checks with the Python standard library:

```sh
python3 -m unittest discover -s tests/realtime_voice -v
```

The optional Gemini Live test opens a short authenticated WebSocket session
and waits for Gemini's `setupComplete` response. Run it from a terminal where
`GEMINI_API_KEY` is set. The key is sent in the HTTPS upgrade header and is not
printed or written to disk:

```sh
GEMINI_API_KEY="$GEMINI_API_KEY" python3 -m unittest discover -s tests/realtime_voice -v
```

Set `GEMINI_LIVE_MODEL` to test another Live API model. The default matches the
model currently used by the firmware.
