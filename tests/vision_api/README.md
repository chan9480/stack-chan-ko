# Camera vision API checks

These tests live outside the firmware tree. The contract tests run offline with
Python's standard library. Live tests send the repository's public camera sample
JPEG to the provider only when the corresponding API key environment variable
is set.

Run the offline checks (live checks are skipped when keys are absent):

```sh
python3 -m unittest discover -s tests/vision_api -v
```

Run the Gemini image request check using a Google AI Studio / Gemini Developer
API key:

```sh
GEMINI_API_KEY='your-key' python3 -m unittest discover -s tests/vision_api -v
```

Optionally set `GEMINI_MODEL` to test a different model. The default is
`gemini-3.8-flash`. To run the OpenAI regression request, set `OPENAI_API_KEY`
and optionally `OPENAI_VISION_MODEL` as well. Keys are read only from the
process environment; the test code does not save or print them.
