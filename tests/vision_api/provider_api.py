"""Protocol helpers used by the standalone camera-vision API tests."""

import base64
import json


GEMINI_ENDPOINT = "https://generativelanguage.googleapis.com/v1beta/models/{model}:generateContent"
OPENAI_ENDPOINT = "https://api.openai.com/v1/chat/completions"


def build_gemini_request(api_key, model, prompt, image_bytes):
    body = {
        "contents": [{
            "parts": [
                {"text": prompt},
                {"inline_data": {
                    "mime_type": "image/jpeg",
                    "data": base64.b64encode(image_bytes).decode("ascii"),
                }},
            ]
        }],
        "generationConfig": {"maxOutputTokens": 120},
    }
    return {
        "url": GEMINI_ENDPOINT.format(model=model),
        "headers": {
            "Content-Type": "application/json",
            "x-goog-api-key": api_key,
        },
        "body": json.dumps(body).encode("utf-8"),
    }


def build_openai_request(api_key, model, prompt, image_bytes):
    image_data = base64.b64encode(image_bytes).decode("ascii")
    body = {
        "model": model,
        "max_tokens": 120,
        "messages": [{
            "role": "user",
            "content": [
                {"type": "text", "text": prompt},
                {"type": "image_url", "image_url": {
                    "url": "data:image/jpeg;base64," + image_data,
                }},
            ],
        }],
    }
    return {
        "url": OPENAI_ENDPOINT,
        "headers": {
            "Content-Type": "application/json",
            "Authorization": "Bearer " + api_key,
        },
        "body": json.dumps(body).encode("utf-8"),
    }


def parse_gemini_text(response):
    candidates = response.get("candidates") or []
    if not candidates:
        raise ValueError("Gemini response has no candidates")
    parts = (candidates[0].get("content") or {}).get("parts") or []
    text = " ".join(part.get("text", "") for part in parts if part.get("text"))
    if not text.strip():
        raise ValueError("Gemini response has no text")
    return text.strip()


def parse_openai_text(response):
    choices = response.get("choices") or []
    if not choices:
        raise ValueError("OpenAI response has no choices")
    text = ((choices[0].get("message") or {}).get("content") or "").strip()
    if not text:
        raise ValueError("OpenAI response has no text")
    return text
