#include "GeminiVisionProvider.h"

#if defined(ENABLE_CAMERA)
#include <ArduinoJson.h>
#include "SpiRamJsonDocument.h"
#include "rootCA/rootCAgoogleGemini.h"

VisionResult GeminiVisionProvider::describeImage(const String& apiKey, const String& requestedModel,
                                                  const String& prompt, String& jpegBase64)
{
    VisionResult result;
    String model = requestedModel.length() ? requestedModel : "gemini-3.8-flash";
    if (!vision_model_is_valid(model)) {
        result.error = "Invalid Gemini vision model name";
        jpegBase64 = String();
        return result;
    }

    String body;
    body.reserve(jpegBase64.length() + prompt.length() + 256);
    body  = "{\"contents\":[{\"parts\":[{\"text\":\"";
    body += vision_json_escape(prompt);
    body += "\"},{\"inline_data\":{\"mime_type\":\"image/jpeg\",\"data\":\"";
    body += jpegBase64;
    body += "\"}}]}],\"generationConfig\":{\"maxOutputTokens\":120}}";
    jpegBase64 = String();

    String url = String("https://generativelanguage.googleapis.com/v1beta/models/") +
                 model + ":generateContent";
    VisionHttpResponse response = vision_http_post_json(url, root_ca_google_gemini,
                                                        "x-goog-api-key", apiKey, body);
    body = String();
    result.httpStatus = response.httpStatus;
    result.error = response.error;
    if (response.httpStatus != 200) {
        if (result.error.length() == 0) result.error = "Gemini returned HTTP " + String(response.httpStatus);
        return result;
    }

    SpiRamJsonDocument doc(response.body.length() + 1024);
    if (deserializeJson(doc, response.body)) {
        result.error = "Gemini response parse error";
        return result;
    }
    JsonArrayConst parts = doc["candidates"][0]["content"]["parts"].as<JsonArrayConst>();
    for (JsonVariantConst part : parts) {
        const char* text = part["text"] | "";
        if (text && *text) {
            if (result.text.length()) result.text += " ";
            result.text += text;
        }
    }
    if (result.text.length() == 0) {
        result.error = "Gemini returned empty content";
        return result;
    }
    result.ok = true;
    return result;
}
#endif
