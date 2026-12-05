import json
import os
from pathlib import Path
import unittest
import urllib.error
import urllib.request

from provider_api import (
    build_gemini_request,
    build_openai_request,
    parse_gemini_text,
    parse_openai_text,
)


PROMPT = "Briefly describe the visible colors and shape."
SAMPLE_JPEG = (Path(__file__).parent / "fixtures" / "camera_sample.jpg").read_bytes()


class RequestContractTests(unittest.TestCase):
    def test_gemini_request_uses_google_api_key_header_and_inline_image(self):
        request = build_gemini_request("test-secret", "gemini-3.8-flash", PROMPT, SAMPLE_JPEG)
        body = json.loads(request["body"])

        self.assertEqual(request["url"], "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.8-flash:generateContent")
        self.assertEqual(request["headers"]["x-goog-api-key"], "test-secret")
        self.assertNotIn("test-secret", request["body"].decode("utf-8"))
        parts = body["contents"][0]["parts"]
        self.assertEqual(parts[0]["text"], PROMPT)
        self.assertEqual(parts[1]["inline_data"]["mime_type"], "image/jpeg")
        self.assertEqual(parts[1]["inline_data"]["data"], __import__("base64").b64encode(SAMPLE_JPEG).decode("ascii"))

    def test_openai_request_preserves_existing_vision_wire_format(self):
        request = build_openai_request("test-secret", "gpt-4o-mini", PROMPT, SAMPLE_JPEG)
        body = json.loads(request["body"])

        self.assertEqual(request["url"], "https://api.openai.com/v1/chat/completions")
        self.assertEqual(request["headers"]["Authorization"], "Bearer test-secret")
        content = body["messages"][0]["content"]
        self.assertEqual(content[0], {"type": "text", "text": PROMPT})
        self.assertTrue(content[1]["image_url"]["url"].startswith("data:image/jpeg;base64,"))

    def test_response_parsers_extract_text_and_reject_empty_responses(self):
        self.assertEqual(parse_gemini_text({"candidates": [{"content": {"parts": [{"text": "red square"}]}}]}), "red square")
        self.assertEqual(parse_openai_text({"choices": [{"message": {"content": "red square"}}]}), "red square")
        with self.assertRaises(ValueError):
            parse_gemini_text({"candidates": []})
        with self.assertRaises(ValueError):
            parse_openai_text({"choices": []})


def post_json(request_data):
    request = urllib.request.Request(
        request_data["url"], data=request_data["body"], headers=request_data["headers"], method="POST"
    )
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            if response.status != 200:
                raise AssertionError("Provider returned HTTP %d" % response.status)
            return json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as error:
        # Google includes useful quota and billing diagnostics in its JSON error
        # response. Keep the API key out of any failure text in case a provider
        # ever echoes request data.
        try:
            payload = json.loads(error.read().decode("utf-8"))
            details = payload.get("error") or {}
            message = details.get("message", "")
            api_key = request_data["headers"].get("x-goog-api-key") or ""
            if api_key:
                message = message.replace(api_key, "[REDACTED]")
            status = details.get("status", "")
            code = details.get("code", error.code)
            diagnostic = " | ".join(part for part in (str(code), status, message) if part)
        except (UnicodeDecodeError, json.JSONDecodeError, AttributeError):
            diagnostic = ""
        suffix = ": " + diagnostic if diagnostic else ""
        raise AssertionError("Provider returned HTTP %d%s" % (error.code, suffix)) from None
    except urllib.error.URLError:
        raise AssertionError("Could not connect to the provider endpoint") from None


class LiveProviderTests(unittest.TestCase):
    @unittest.skipUnless(os.environ.get("GEMINI_API_KEY"), "Set GEMINI_API_KEY to run the paid Gemini integration check")
    def test_gemini_accepts_image_and_returns_text(self):
        model = os.environ.get("GEMINI_MODEL", "gemini-3.8-flash")
        request = build_gemini_request(os.environ["GEMINI_API_KEY"], model, PROMPT, SAMPLE_JPEG)
        response = post_json(request)
        self.assertGreater(len(parse_gemini_text(response)), 0)

    @unittest.skipUnless(os.environ.get("OPENAI_API_KEY"), "Set OPENAI_API_KEY to run the OpenAI regression check")
    def test_openai_vision_still_accepts_image_and_returns_text(self):
        model = os.environ.get("OPENAI_VISION_MODEL", "gpt-4o-mini")
        request = build_openai_request(os.environ["OPENAI_API_KEY"], model, PROMPT, SAMPLE_JPEG)
        response = post_json(request)
        self.assertGreater(len(parse_openai_text(response)), 0)


if __name__ == "__main__":
    unittest.main()
