#if defined(REALTIME_API)

#ifndef _GEMINI_LIVE_H
#define _GEMINI_LIVE_H

#include <Arduino.h>
#include <M5Unified.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "StackchanExConfig.h"
#include "SpiRamJsonDocument.h"
#include "../ChatHistory.h"
#include "../RealtimeLLMBase.h"
#include "../ChatGPT/FunctionCall.h"
#include <WebSocketsClient.h>


class GeminiLive: public RealtimeLLMBase{
public:   //本当はprivateにしたいところだがコールバック関数にthisポインタを渡して使うためにpublicとした
    MCPClient* mcpClient[LLM_N_MCP_SERVERS_MAX];
    FunctionCall* fnCall;
    
    String role;
    String userInfo;
    String systemRole;

    // pushUserText is called by touch/reaction/scheduler code outside the
    // WebSocket task. Queue one prompt and send it only from onWebSocketTick.
    SemaphoreHandle_t proactiveMux = NULL;
    String pendingProactiveText;
    volatile bool hasPendingProactive = false;

    // Session state. All of these are read and written on the WebSocket task
    // except reconnectRequest, which any task may set.
    volatile bool reconnectRequest = false;   // persona switch → fresh session
    bool setupDone = false;                   // setupComplete received on this connection
    bool goAwayPending = false;               // server announced the connection will close
    String resumeHandle;                      // latest resumable sessionResumption handle
    uint32_t lastServerMsgMs = 0;             // last server message while waiting/speaking

public:
    GeminiLive(llm_param_t param);

    virtual void chat(String text, const char *base64_buf = NULL) {};   //dummy
    virtual String& buildInputAudioJson(String& jsonBuf, String& base64);
    virtual void endRealtimeInputStream();
    virtual void load_role();
    void pushUserText(const String& text) override;
    void onWebSocketTick() override;
    void requestReconnect() override;
    bool isSessionReady() override { return webSocket.isConnected() && setupDone; }
    bool supportsInterrupt() override { return true; }
};


#endif  //_GEMINI_LIVE_H

#endif  //REALTIME_API
