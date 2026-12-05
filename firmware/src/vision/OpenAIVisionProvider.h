#ifndef STACKCHAN_OPENAI_VISION_PROVIDER_H
#define STACKCHAN_OPENAI_VISION_PROVIDER_H

#include "VisionProvider.h"

class OpenAIVisionProvider : public VisionProvider {
public:
    const char* id() const override { return "openai"; }
    VisionResult describeImage(const String& apiKey, const String& model,
                               const String& prompt, String& jpegBase64) override;
};

#endif
