#if defined(REALTIME_API)

#ifndef _REALTIME_LLM_BASE_H
#define _REALTIME_LLM_BASE_H

#include <Arduino.h>
#include <M5Unified.h>
#include "StackchanExConfig.h"
#include "SpiRamJsonDocument.h"
#include "ChatHistory.h"
#include "LLMBase.h"
#include <WebSocketsClient.h>

//#define REALTIME_API_RECORD_TEST

#define GEMINI_PROMPT_MAX_SIZE   (1024*50)

#define RT_REC_LENGTH       (2000)      //0.125s 
#define RT_REC_SAMPLE_RATE  (16000)

#ifdef REALTIME_API_RECORD_TEST
#define REALTIME_RECORD_TIMEOUT     (4 * 1000)      //ms  ※録音テスト再生用バッファのサイズに合わせる
#else
#define REALTIME_RECORD_TIMEOUT     (30 * 1000)      //ms
#endif

extern String InitBuffer;
extern const String json_ChatString;

class RealtimeLLMBase: public LLMBase{
//private:
public:   //本当はprivateにしたいところだがコールバック関数にthisポインタを渡して使うためにpublicとした
    WebSocketsClient webSocket;
    SpiRamJsonDocument msgDoc;

    // for record
    //
    //int16_t* rtRecBuf;
    int rtRecSamplerate;
    int rtRecLength;
    bool realtime_recording;
    bool realtimeInputStreamOpen;
    bool response_done;
    portTickType startTime;

#ifdef REALTIME_API_RECORD_TEST
    int16_t* recTestBuf;
    int recTestLenMax;
    int recTestLenCnt;
#endif

    // for play
    //
    uint8_t* audioBuf[2];    // Base64をデコードして得た音声データを格納するバッファ。再生直後に更新すると音が切れたのでダブルバッファとした
    int nextBufIdx;          // 次回データを格納するダブルバッファの面（0 or 1）

public:
    RealtimeLLMBase(llm_param_t param);

    virtual void chat(String text, const char *base64_buf = NULL) {};   //dummy
    virtual String& buildInputAudioJson(String& jsonBuf, String& base64) = 0;
    // Provider-specific signal to flush/finalize input when microphone capture stops.
    virtual void endRealtimeInputStream() {}

    // Inject a proactive user-role message and trigger a response. Used for
    // scheduled greetings (midnight bedtime, weekday morning briefings).
    // Default no-op; concrete realtime LLMs override. MUST be cheap and
    // thread-safe: it is called from the loop/HTTP/scheduler task, NOT the
    // WebSocket task, so it may only enqueue — never touch webSocket directly.
    virtual void pushUserText(const String& text) {}

    // Called from the WebSocket task each iteration (after webSocket.loop()), so
    // it is the only safe place outside the event callback to touch webSocket.
    // Concrete realtime LLMs use it to drain queued proactive text and to run the
    // response-timeout watchdog. Default no-op.
    virtual void onWebSocketTick() {}

    void invokeWebSocketLoopTask(void);
    void suspendWebSocketLoopTask(void);
    void resumeWebSocketLoopTask(void);
    void webSocketProcess();
    int getAudioLevel();
    void startRealtimeRecord();
    void stopRealtimeRecord();
    void resetRealtimeRecordStartTime();
    portTickType checkRealtimeRecordTimeout();
    bool isRealtimeRecording() {return realtime_recording;};

    // The mic re-opens after Stack-chan's reply ONLY in a conversation the user
    // started (head double tap). Replies to proactive lines (pet/fall/battery
    // remarks, bedtime greeting, schedules, camera) leave the mic off.
    // Ends on the user's double tap, the 30 s listening timeout, or sleep.
    volatile bool userConversation = false;
    void beginUserConversation() { userConversation = true; startRealtimeRecord(); }
    void endUserConversation()   { userConversation = false; stopRealtimeRecord(); }
    void resumeRecordIfUserConversation() { if (userConversation) startRealtimeRecord(); }

    // Barge-in: the user double-taps the head while Stack-chan is talking.
    // Called from the loop task; the provider handles it on the WebSocket task
    // (stops playback, releases mutexAudio, drops the rest of that reply's
    // audio, starts a user conversation). Providers that can't do this return
    // false from supportsInterrupt() and the tap is ignored while speaking.
    virtual bool supportsInterrupt() { return false; }
    void requestInterrupt() { interruptRequest = true; }
    volatile bool interruptRequest = false;
    volatile bool dropTurnAudio = false;    // ignore audio until the interrupted turn ends

    // True while a tool call is running (before the reply's audio starts):
    // the face shows a "thinking" look and the LED ring turns purple.
    volatile bool thinking = false;

    int base64_decode(const char* input, int size, char* output);
    void hexdump(const void *mem, uint32_t len, uint8_t cols = 16);
    void streamAudioDelta(String& delta);

    // for TTS
    //
    String outputText;

    // Connection health for the web status panel (/status). Written on the
    // WebSocket task, read from the web handler; plain counters, no locking.
    volatile uint32_t statConnects = 0;
    volatile uint32_t statDisconnects = 0;
    volatile uint32_t statWatchdogResets = 0;
    volatile uint32_t statLastEventMs = 0;
    char statLastEvent[64] = "";
    void noteEvent(const char* ev) {
        strncpy(statLastEvent, ev, sizeof(statLastEvent) - 1);
        statLastEvent[sizeof(statLastEvent) - 1] = '\0';
        statLastEventMs = millis();
    }
    // True once the provider session is ready to accept input.
    virtual bool isSessionReady() { return webSocket.isConnected(); }

};


#endif  //_REALTIME_LLM_BASE_H

#endif  //REALTIME_API
