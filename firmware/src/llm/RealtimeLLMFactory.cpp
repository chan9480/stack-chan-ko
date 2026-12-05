#include "RealtimeLLMFactory.h"

#if defined(REALTIME_API)
#include "ChatGPT/RealtimeChatGPT.h"
#include "Gemini/GeminiLive.h"

RealtimeLLMBase* createRealtimeLLMProvider(const String& provider, llm_param_t param)
{
    if (provider == "openai") return new RealtimeChatGPT(param);
    if (provider == "gemini" || provider == "google_ai_studio") return new GeminiLive(param);

    // A future Grok Live implementation can be registered here independently.
    return nullptr;
}
#endif
