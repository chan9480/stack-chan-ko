#ifndef STACKCHAN_GEMINI_VISION_PROVIDER_H
#define STACKCHAN_GEMINI_VISION_PROVIDER_H

#include "VisionProvider.h"

class GeminiVisionProvider : public VisionProvider {
public:
    const char* id() const override { return "gemini"; }
    VisionResult describeImage(const String& apiKey, const String& model,
                               const String& prompt, String& jpegBase64) override;
};

#endif
