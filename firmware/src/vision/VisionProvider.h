#ifndef STACKCHAN_VISION_PROVIDER_H
#define STACKCHAN_VISION_PROVIDER_H

#include <Arduino.h>

struct VisionResult {
    bool ok = false;
    int httpStatus = 0;
    String text;
    String error;
};

struct VisionHttpResponse {
    int httpStatus = 0;
    String body;
    String error;
};

class VisionProvider {
public:
    virtual ~VisionProvider() {}
    virtual const char* id() const = 0;
    virtual VisionResult describeImage(const String& apiKey, const String& model,
                                       const String& prompt, String& jpegBase64) = 0;
};

VisionHttpResponse vision_http_post_json(const String& url, const char* rootCa, const String& apiKeyHeader,
                                         const String& apiKey, const String& body);
String vision_json_escape(const String& input);
bool vision_model_is_valid(const String& model);

#endif
