#include "VisionProvider.h"

#if defined(ENABLE_CAMERA)
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

VisionHttpResponse vision_http_post_json(const String& url, const char* rootCa, const String& apiKeyHeader,
                                         const String& apiKey, const String& body)
{
    VisionHttpResponse result;
    WiFiClientSecure client;
    client.setCACert(rootCa);

    HTTPClient https;
    https.setTimeout(20000);
    if (!https.begin(client, url)) {
        result.error = "HTTPS begin failed";
        return result;
    }

    https.addHeader("Content-Type", "application/json");
    https.addHeader(apiKeyHeader, apiKey);
    int code = https.POST(body);
    result.httpStatus = code;
    if (code > 0) {
        result.body = https.getString();
    } else {
        result.error = https.errorToString(code);
    }
    https.end();
    return result;
}

String vision_json_escape(const String& input)
{
    String escaped;
    escaped.reserve(input.length() + 16);
    for (size_t i = 0; i < input.length(); ++i) {
        char c = input[i];
        switch (c) {
        case '\\': escaped += "\\\\"; break;
        case '"': escaped += "\\\""; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
        default:
            if (static_cast<uint8_t>(c) < 0x20) escaped += ' ';
            else escaped += c;
        }
    }
    return escaped;
}

bool vision_model_is_valid(const String& model)
{
    if (model.length() == 0 || model.length() > 80) return false;
    for (size_t i = 0; i < model.length(); ++i) {
        char c = model[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')) return false;
    }
    return true;
}
#endif
