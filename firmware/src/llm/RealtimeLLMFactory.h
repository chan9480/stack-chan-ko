#ifndef STACKCHAN_REALTIME_LLM_FACTORY_H
#define STACKCHAN_REALTIME_LLM_FACTORY_H

#if defined(REALTIME_API)
#include "RealtimeLLMBase.h"

// Add future realtime providers here while keeping device initialization stable.
RealtimeLLMBase* createRealtimeLLMProvider(const String& provider, llm_param_t param);
#endif

#endif
