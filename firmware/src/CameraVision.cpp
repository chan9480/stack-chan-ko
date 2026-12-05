#include <Arduino.h>
#include "CameraVision.h"
#include "Robot.h"
#include "StackchanExConfig.h"
#if defined(REALTIME_API)
#include "llm/RealtimeLLMBase.h"
#endif
#if defined(ENABLE_CAMERA)
#include "driver/Camera.h"
#include "vision/GeminiVisionProvider.h"
#include "vision/OpenAIVisionProvider.h"
#endif

extern bool isOffline;
extern StackchanExConfig system_config;

static volatile bool s_busy = false;
bool camera_is_busy() { return s_busy; }
void camera_vision_init() {}

bool camera_vision_look(const String& hint) {
#if defined(ENABLE_CAMERA) && defined(REALTIME_API)
    if (isOffline || robot == nullptr || robot->llm == nullptr) return false;
    if (s_busy) return false;
    s_busy = true;

    String b64;
    bool ok = camera_capture_base64(b64);
    if (!ok || b64.length() == 0) { s_busy = false; Serial.println("[vision] capture failed"); return false; }

    String p = hint.length() ? hint
                             : String("이 이미지에 보이는 것을 한국어로 한 문장으로 아주 간단히 설명해줘.");

    ex_config_s config = system_config.getExConfig();
    String providerName = config.vision.provider;
    VisionProvider* provider = nullptr;
    OpenAIVisionProvider openaiProvider;
    GeminiVisionProvider geminiProvider;
    if (providerName == "openai") provider = &openaiProvider;
    else if (providerName == "gemini" || providerName == "google_ai_studio") provider = &geminiProvider;
    if (provider == nullptr) {
        s_busy = false;
        Serial.printf("[vision] unsupported provider: %s\n", providerName.c_str());
        return false;
    }

    String apiKey = system_config.getVisionAPIKey();
    if (apiKey.length() == 0 && providerName == "openai") {
        apiKey = system_config.getAPISetting()->ai_service; // Preserve existing OpenAI setup.
    }
    if (apiKey.length() == 0) {
        s_busy = false;
        Serial.println("[vision] missing vision API key in SC_SecConfig.yaml");
        return false;
    }

    VisionResult result = provider->describeImage(apiKey, config.vision.model, p, b64);
    s_busy = false;
    if (!result.ok) {
        Serial.printf("[vision] %s request failed (HTTP %d): %s\n",
                      provider->id(), result.httpStatus, result.error.c_str());
        return false;
    }

    String inject = String("[방금 카메라로 본 것: ") + result.text +
                    "] 이걸 가족에게 자연스럽게 한두 문장으로 말해줘. 너무 길지 않게.";
    ((RealtimeLLMBase*)robot->llm)->pushUserText(inject);
    Serial.printf("[vision] %s\n", result.text.c_str());
    return true;
#else
    (void)hint;
    return false;
#endif
}
