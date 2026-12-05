#include "OpenAIVisionProvider.h"

#if defined(ENABLE_CAMERA)
#include <ArduinoJson.h>
#include "SpiRamJsonDocument.h"
#include "rootCA/rootCACertificate.h"

VisionResult OpenAIVisionProvider::describeImage(const String& apiKey, const String& requestedModel,
                                                  const String& prompt, String& jpegBase64)
{
    VisionResult result;
    String model = requestedModel.length() ? requestedModel : "gpt-4o-mini";
    if (!vision_model_is_valid(model)) {
        result.error = "Invalid OpenAI vision model name";
        jpegBase64 = String();
        return result;
    }

    String body;
    body.reserve(jpegBase64.length() + prompt.length() + 256);
    body  = "{\"model\":\"" + model + "\",\"max_tokens\":120,\"messages\":[{\"role\":\"user\",\"content\":[";
    body += "{\"type\":\"text\",\"text\":\"" + vision_json_escape(prompt) + "\"},";
    body += "{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/jpeg;base64,";
    body += jpegBase64;
    body += "\"}}]}]}";
    jpegBase64 = String();

    VisionHttpResponse response = vision_http_post_json(
        "https://api.openai.com/v1/chat/completions", root_ca_openai,
        "Authorization", String("Bearer ") + apiKey, body);
    body = String();
    result.httpStatus = response.httpStatus;
    result.error = response.error;
    if (response.httpStatus != 200) {
        if (result.error.length() == 0) result.error = "OpenAI returned HTTP " + String(response.httpStatus);
        return result;
    }

    SpiRamJsonDocument doc(response.body.length() + 1024);
    if (deserializeJson(doc, response.body)) {
        result.error = "OpenAI response parse error";
        return result;
    }
    result.text = doc["choices"][0]["message"]["content"] | "";
    if (result.text.length() == 0) {
        result.error = "OpenAI returned empty content";
        return result;
    }
    result.ok = true;
    return result;
}
#endif
