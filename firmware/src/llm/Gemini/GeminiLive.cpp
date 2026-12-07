#if defined(REALTIME_API)

#include <Arduino.h>
#include <M5Unified.h>
#include <Avatar.h>
#include "share/Mutex.h"
//#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "rootCA/rootCAgoogleGemini.h"
#include <ArduinoJson.h>
#include "SpiRamJsonDocument.h"
#include "GeminiLive.h"
#include "../ChatGPT/FunctionCall.h"    // GeminiとChatGPTのFunction Calling仕様は共通
//#include "MCPClient.h"
#include "Robot.h"

#include <base64.h>
#include "libb64/cdecode.h"
#include <WebSocketsClient.h>

using namespace m5avatar;
extern Avatar avatar;

// Silence from the server while a reply is expected or playing (ms).
static const uint32_t GEMINI_RESPONSE_TIMEOUT_MS = 30000;

static const char session_update[] =
        "{"
          "\"setup\": {"
            "\"model\": \"models/gemini-2.5-flash-native-audio-preview-12-2025\","
            "\"generationConfig\": {"
#ifndef REALTIME_API_WITH_TTS
              "\"responseModalities\": [\"AUDIO\"],"
              // The native-audio model thinks before every reply by default,
              // which delays short reactions (pet, touch, idle talk).
              "\"thinkingConfig\": {\"thinkingBudget\": 0}"
#else
              "\"responseModalities\": [\"TEXT\"]"
              // 2026.2.5現在、出力形式をテキストに設定すると Code: 1007 (Cannot extract voices from a non-audio request.)
              // というエラーが返ってくる。Googleに対してissueは投げられている模様 (https://github.com/livekit/agents/issues/4423)
#endif
            "},"
            "\"realtimeInputConfig\": {"
              "\"automaticActivityDetection\": {"
                "\"disabled\": false,"
                "\"prefixPaddingMs\": 200,"
                "\"silenceDurationMs\": 800"
              "}"
            "},"
            // Live connections are closed by the server after a few minutes and
            // audio sessions are length-limited. Compression lifts the session
            // length limit; resumption keeps the context across reconnects.
            "\"contextWindowCompression\": {\"slidingWindow\": {}},"
            "\"sessionResumption\": {},"
            "\"tools\": ["
              "{\"functionDeclarations\": []},"
              "{\"googleSearch\": {}}"
            "],"
            "\"systemInstruction\": {"
              "\"parts\": [{\"text\": \"You are an AI robot named Stack-chan. Please speak in Japanese.\"}],"
              "\"role\": \"user\""
            "}"
          "}"
        "}";

static const char input_audio_append[] =
        "{"
          "\"realtimeInput\": {"
            "\"audio\":{"
              "\"data\": \"REPLACE_TO_AUDIO_BASE64\","
              "\"mimeType\": \"audio/pcm;rate=16000\""
            "}"
          "}"
        "}";

// for debug (音声の代わりにテキストのプロンプトを入力する)
//
static const char input_text[] =
     "{"
        "\"client_content\": {"
          "\"turn_complete\": true,"
          "\"turns\": [{"
              "\"role\": \"user\","
              "\"parts\": ["
                  "{\"inline_data\": {\"mime_type\": \"text/plain\", \"data\": \"REPLACE_TO_TEXT_BASE64\"}}"
              "]"
          "}]"
        "}"
      "}";

// WebSocketのコールバック関数としてクラスメソッドを渡せないので、コールバック関数を
// 通常の関数にして静的変数を経由してクラスのthisポインタを渡す。
static GeminiLive* p_this;
static void webSocketEvent(WStype_t type, uint8_t * payload, size_t length) {
    String msgType, delta;
    DeserializationError error;

	switch(type) {
		case WStype_DISCONNECTED:
			Serial.printf("[WSc] Disconnected!\n");
      p_this->statDisconnects++;
      p_this->noteEvent("disconnected");

      // A connection that closes before setupComplete may have been rejected
      // because of a stale resumption handle; start the next one fresh.
      if (!p_this->setupDone && p_this->resumeHandle.length() > 0) {
        Serial.println("[Gemini] closed before setup; dropping resumption handle");
        p_this->resumeHandle = "";
      }
      p_this->setupDone = false;
      p_this->goAwayPending = false;
      p_this->lastServerMsgMs = 0;
      p_this->dropTurnAudio = false;
      p_this->thinking = false;

      // Gemini Liveは応答の音声が長くなると途中でDisconnectすることがあるため、ストリーミング再生の終了処理を行う。
      // ※Disconnectの原因究明までの暫定処置
      if(p_this->speaking == true){
        while (M5.Speaker.isPlaying()) { vTaskDelay(1); }
        M5.Speaker.end();
        M5.Mic.begin();
        exitMutexAudio();
        p_this->resumeRecordIfUserConversation();   // only after a user-started turn

        for(int i=0; i<2; i++){
            memset(p_this->audioBuf[i], 0, 100 * 1024);
        }
        p_this->speaking = false;
      }

			break;
		case WStype_CONNECTED:
			Serial.printf("[WSc] Connected to url: %s\n", payload);
            p_this->statConnects++;
            p_this->noteEvent("connected");

            /*
             * JSON "setup"でAPIの振る舞いをカスタマイズする
             */
            {
                SpiRamJsonDocument sessionUpdateDoc(1024*10);
                DeserializationError error = deserializeJson(sessionUpdateDoc, session_update);
                if (error) {
                    Serial.println("webSocketEvent: JSON deserialization error (session_update)");
                }

                // instructionsにロール、前回会話の要約を設定
                //
                Serial.printf("role: %s\n", p_this->role.c_str());
                Serial.printf("sysRole: %s\n", p_this->systemRole.c_str());
                Serial.printf("userInfo: %s\n", p_this->userInfo.c_str());
                sessionUpdateDoc["setup"]["systemInstruction"]["parts"][0]["text"] = p_this->role;
                sessionUpdateDoc["setup"]["systemInstruction"]["parts"][1]["text"] = p_this->systemRole;
                sessionUpdateDoc["setup"]["systemInstruction"]["parts"][2]["text"] = p_this->userInfo;

                if (p_this->resumeHandle.length() > 0) {
                    sessionUpdateDoc["setup"]["sessionResumption"]["handle"] = p_this->resumeHandle;
                    Serial.println("[Gemini] resuming previous session");
                }

                // MCP tools listをfunctionとして挿入
                //
                for(int s=0; s < p_this->param.llm_conf.nMcpServers; s++){
                    if(true == p_this->param.llm_conf.mcpServer[s].disabled){
                        continue;
                    }
                    if(!p_this->mcpClient[s]->isConnected()){
                        continue;
                    }

                    for(int t=0; t < p_this->mcpClient[s]->nTools; t++){
                        sessionUpdateDoc["setup"]["tools"][0]["functionDeclarations"].add(p_this->mcpClient[s]->toolsListDoc["result"]["tools"][t]);
                        if(!sessionUpdateDoc["setup"]["tools"][0]["functionDeclarations"][t]["parameters"]["additionalProperties"].isNull()){
                            // additionalPropertiesはGeminiで非対応のため削除する
                            sessionUpdateDoc["setup"]["tools"][0]["functionDeclarations"][t]["parameters"].remove("additionalProperties");
                        }
                    }
                }

                // FunctionCall.cppで定義したfunctionをsession.updateに挿入
                //
                SpiRamJsonDocument functionsDoc(1024*10);
                error = deserializeJson(functionsDoc, json_Functions.c_str());
                if (error) {
                    Serial.println("FunctionCall: JSON deserialization error");
                }

                int nFuncs = functionsDoc.size();
                for(int i=0; i<nFuncs; i++){
                    sessionUpdateDoc["setup"]["tools"][0]["functionDeclarations"].add(functionsDoc[i]);
                }


                String sessionUpdateStr;
                serializeJson(sessionUpdateDoc, sessionUpdateStr);
                String jsonPretty;
                serializeJsonPretty(sessionUpdateDoc, jsonPretty);
                Serial.printf("[WSc] session update json: %s\n", jsonPretty.c_str());
                p_this->webSocket.sendTXT(sessionUpdateStr.c_str());
            }
			break;
		case WStype_TEXT:
		case WStype_BIN:
			// No per-frame logging: audio arrives as many frames per second and
			// USB-CDC writes on this task make playback choppy (same as OpenAI side).

            error = deserializeJson(p_this->msgDoc, (const char*)payload, length);
            if (error) {
                Serial.printf("WebSocket Event: JSON deserialization error %d\n", error.code());
                break;
            }
            if (p_this->lastServerMsgMs != 0) p_this->lastServerMsgMs = millis();

            if(!p_this->msgDoc["sessionResumptionUpdate"].isNull()){
                if (p_this->msgDoc["sessionResumptionUpdate"]["resumable"] | false) {
                    const char* handle = p_this->msgDoc["sessionResumptionUpdate"]["newHandle"] | "";
                    if (handle[0] != '\0') p_this->resumeHandle = handle;
                }
            }
            else if(!p_this->msgDoc["goAway"].isNull()){
                Serial.printf("[Gemini] goAway (timeLeft=%s)\n", p_this->msgDoc["goAway"]["timeLeft"] | "?");
                p_this->goAwayPending = true;
                p_this->noteEvent("goAway");
            }
            else if(!p_this->msgDoc["setupComplete"].isNull()){
                Serial.printf("[WSc] setupComplete\n");
                p_this->setupDone = true;
                p_this->noteEvent(p_this->resumeHandle.length() ? "setupComplete (resumed)" : "setupComplete");
                avatar.setSpeechText("");

#if 0   // for debug (音声の代わりにテキストのプロンプトを入力する)
                String text_base64;
                text_base64 = base64::encode((u8*)"What time is it now ?", strlen("What time is it now ?"));
                String json(input_text);
                json.replace("REPLACE_TO_TEXT_BASE64", text_base64.c_str());
                Serial.printf("[WSc] input text for test: %s\n", json.c_str());
                p_this->webSocket.sendTXT(json);
#endif
            }
            else {
              JsonArray parts = p_this->msgDoc["serverContent"]["modelTurn"]["parts"].as<JsonArray>();
              for (JsonObject part : parts) {
                if (!part["text"].isNull()) Serial.printf("[WSc] modelTurn text: %s\n", part["text"].as<const char*>());
#ifndef REALTIME_API_WITH_TTS
                if (!part["inlineData"]["data"].isNull()) {
                  if (p_this->dropTurnAudio) continue;   // rest of a reply the user cut off
                  p_this->thinking = false;
                  if (p_this->speaking == false) {
                    Serial.printf("[WSc] model audio started\n");
                    p_this->stopRealtimeRecord();
                    enterMutexAudio();
                    M5.Mic.end();
                    M5.Speaker.begin();
                    p_this->speaking = true;
                  }
                  if (p_this->lastServerMsgMs == 0) p_this->lastServerMsgMs = millis();   // arm watchdog
                  delta = part["inlineData"]["data"].as<String>();
                  p_this->streamAudioDelta(delta);
                }
#endif
              }

              // Process tool calls and turn completion independently of model
              // parts: final audio and turnComplete can arrive in one message.
              if(!p_this->msgDoc["toolCall"]["functionCalls"][0].isNull()){
                Serial.printf("[WSc] toolCall: %s\n", payload);
                JsonArray calls = p_this->msgDoc["toolCall"]["functionCalls"].as<JsonArray>();
                // "생각 중" face/LED only for tools that take a while (network,
                // MCP). The model calls set_avatar_expression on nearly every
                // reply; that and play_sound are instant and must not trigger it.
                if (!p_this->dropTurnAudio) {
                  for (JsonObject call : calls) {
                    const char* n = call["name"] | "";
                    if (strcmp(n, "set_avatar_expression") != 0 && strcmp(n, "play_sound") != 0) { p_this->thinking = true; break; }
                  }
                }
                SpiRamJsonDocument toolResponseDoc(4096);
                JsonArray responses = toolResponseDoc["toolResponse"]["functionResponses"].to<JsonArray>();

                // Gemini Live supplies args as a JSON object and may batch
                // multiple calls. Serialize each argument object and answer
                // every call with its matching id and name.
                for (JsonObject call : calls) {
                    String name = call["name"].as<String>();
                    String args;
                    serializeJson(call["args"], args);
                    String callId = call["id"].as<String>();
                    Serial.printf("[WSc] function call: %s id=%s\n", name.c_str(), callId.c_str());

                    String result = p_this->fnCall->exec_calledFunc(name.c_str(), args.c_str());
                    JsonObject response = responses.add<JsonObject>();
                    response["name"] = name;
                    response["id"] = callId;
                    response["response"]["result"] = result;
                }

                String json;
                serializeJson(toolResponseDoc, json);
                Serial.printf("[WSc] function response: %s\n", json.c_str());
                p_this->webSocket.sendTXT(json);
              }
              if (p_this->msgDoc["serverContent"]["interrupted"] | false) {
                // The server stopped the reply (barge-in): nothing more of it will come.
                Serial.println("[WSc] interrupted");
                p_this->lastServerMsgMs = 0;   // that turn is over; a new reply re-arms the watchdog
                p_this->dropTurnAudio = false;
                p_this->thinking = false;
              }
              if(!p_this->msgDoc["serverContent"]["turnComplete"].isNull()){
                Serial.printf("[WSc] turnComplete: %s\n", payload);
                p_this->lastServerMsgMs = 0;   // disarm watchdog
                p_this->thinking = false;
                if (p_this->dropTurnAudio) {
                  // End of a reply the user interrupted: playback was already
                  // stopped and listening started in onWebSocketTick.
                  p_this->dropTurnAudio = false;
                }

#ifndef REALTIME_API_WITH_TTS
                // Only undo the mic→speaker handoff if this turn made one. A turn
                // with no audio (tool-only reply, noise) left the mic running and
                // never took mutexAudio.
                if (p_this->speaking) {
                  while (M5.Speaker.isPlaying()) { vTaskDelay(1); }
                  M5.Speaker.end();
                  M5.Mic.begin();
                  exitMutexAudio();
                  p_this->resumeRecordIfUserConversation();   // only after a user-started turn

                  for(int i=0; i<2; i++){
                      memset(p_this->audioBuf[i], 0, 100 * 1024);
                  }
                  p_this->speaking = false;
                }
#else
                p_this->response_done = true;
#endif
              }
            }

            break;
		case WStype_ERROR:
            p_this->noteEvent("websocket error");
		case WStype_FRAGMENT_TEXT_START:
		case WStype_FRAGMENT_BIN_START:
		case WStype_FRAGMENT:
		case WStype_FRAGMENT_FIN:
 			Serial.printf("[WSc] payload: %s\n", payload);		
            break;
        default:
			Serial.printf("[WSc] Unknown event\n");
            //Serial.printf("[WSc] payload: %s\n", payload);
            break;
	}

}


GeminiLive::GeminiLive(llm_param_t param) : RealtimeLLMBase(param)
{
  proactiveMux = xSemaphoreCreateMutex();
  p_this = this;    //コールバック関数に静的変数経由でthisポインタを渡す
  msgDoc = SpiRamJsonDocument(1024*150);

  initMcpClientList(mcpClient, param.llm_conf.mcpServer, param.llm_conf.nMcpServers);
  fnCall = new FunctionCall(param, this, mcpClient);
  //fnCall->init_func_call_settings(robot->m_config);

  enableMemory(param.llm_conf.enableMemory);
  if(enableMemory()){
    Serial.println("Memory is enabled");
    M5.Lcd.println("Memory is enabled");
  }

  load_role();


  // WebSocket connect
  //
  avatar.setSpeechText("Connecting...");
  webSocket.beginSslWithCA("generativelanguage.googleapis.com", 443, "/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent", root_ca_google_gemini);
  
  webSocket.onEvent(webSocketEvent);
  String auth = "x-goog-api-key: " + param.api_key;
  
  //webSocket.setAuthorization(auth.c_str());
  webSocket.setExtraHeaders(auth.c_str());

  // try ever 5000 again if connection has failed
  webSocket.setReconnectInterval(5000);

}


void GeminiLive::load_role(){
  Serial.println("Load role from SPIFFS.");
  if(enableMemory()){
    systemRole = systemRole_memory;
  }else{
    systemRole = systemRole_noMemory;
  }
  systemRole += " " + systemRole_realtimeAvatarExpression;

  if(load_system_prompt_from_spiffs()){
    role = String((const char*)systemPrompt["messages"][SYSTEM_PROMPT_INDEX_USER_ROLE]["content"]);
    //Serial.printf("role length: %d\n", role.length());
    if (role == "") {
      Serial.println("SPIFFS user role is empty. set default role.");
      role = defaultRole;
    }

    userInfo = String((const char*)systemPrompt["messages"][SYSTEM_PROMPT_INDEX_USER_INFO]["content"]);
    //Serial.println(userInfo);
    int idx = userInfo.indexOf("User Info");
    if(idx < 0 || !enableMemory()){
      userInfo = "User Info: ";
    }
  }else{
    // load_system_prompt_from_spiffs()内でSPIFFSからの取得失敗かつ
    // デフォルトのシステムプロンプト設定に失敗した場合（通常起こり得ない）。
    role = defaultRole;
    userInfo = "User Info: ";
  }
}

String& GeminiLive::buildInputAudioJson(String& jsonBuf, String& base64)
{
    jsonBuf.concat(input_audio_append);
    jsonBuf.replace("REPLACE_TO_AUDIO_BASE64", base64);
    //Serial.println(jsonBuf);
    return jsonBuf;
}

void GeminiLive::endRealtimeInputStream()
{
    // Automatic activity detection is enabled by default. This flushes any
    // buffered final speech when the user stops or the local listen timer ends.
    webSocket.sendTXT("{\"realtimeInput\":{\"audioStreamEnd\":true}}");
}

void GeminiLive::pushUserText(const String& text)
{
  if (text.length() == 0 || proactiveMux == NULL) return;
  xSemaphoreTake(proactiveMux, portMAX_DELAY);
  if (hasPendingProactive) {
    Serial.printf("[Gemini] proactive busy, dropping: %s\n", text.c_str());
  } else {
    pendingProactiveText = text;
    hasPendingProactive = true;
  }
  xSemaphoreGive(proactiveMux);
}

void GeminiLive::onWebSocketTick()
{
  // (-1) Barge-in (head double tap while talking). Runs on this task because
  // playback and mutexAudio belong to it.
  if (interruptRequest) {
    interruptRequest = false;
    if (speaking) {
#ifndef REALTIME_API_WITH_TTS
      M5.Speaker.stop();
      M5.Speaker.end();
      M5.Mic.begin();
      exitMutexAudio();
      for (int i = 0; i < 2; i++) memset(audioBuf[i], 0, 100 * 1024);
#endif
      speaking = false;
      dropTurnAudio = true;          // until turnComplete / interrupted
      lastServerMsgMs = millis();    // watchdog still guards a turn that never ends
      Serial.println("[Gemini] user interrupt: playback stopped");
    }
    thinking = false;
    noteEvent("user interrupt");
    beginUserConversation();
    return;
  }

  // (0) Persona switch: drop the session so the next setup carries the new role.
  // The resumption handle would restore the old system instruction, so clear it.
  if (reconnectRequest) {
    reconnectRequest = false;
    resumeHandle = "";
    lastServerMsgMs = 0;
    Serial.println("[persona] reconnecting to apply new persona");
    webSocket.disconnect();
    return;
  }

  // (1) Response watchdog. If a reply stops mid-way or a proactive prompt never
  // gets one, `speaking` would stay true with the mic off and mutexAudio held,
  // which silences every later reaction. Reconnect; the DISCONNECTED handler
  // restores the mic.
  if (lastServerMsgMs != 0 && (millis() - lastServerMsgMs) > GEMINI_RESPONSE_TIMEOUT_MS) {
    Serial.printf("[wdt] Gemini no response for %ums — reconnect\n", (unsigned)(millis() - lastServerMsgMs));
    lastServerMsgMs = 0;
    statWatchdogResets++;
    noteEvent("watchdog reconnect");
    webSocket.disconnect();
    return;
  }

  // (2) The server announced it will close this connection. Reconnect between
  // turns (with the resumption handle) instead of being cut off mid-reply.
  if (goAwayPending && !speaking && !realtime_recording) {
    goAwayPending = false;
    Serial.println("[Gemini] reconnecting after goAway");
    webSocket.disconnect();
    return;
  }

  // (3) Drain a queued proactive prompt once the session is ready.
  if (!hasPendingProactive || !webSocket.isConnected() || !setupDone || speaking) return;

  // Stop capture first. RealtimeLLMBase::webSocketProcess sends audioStreamEnd
  // after this hook; wait for the next tick before sending clientContent.
  if (realtime_recording) {
    stopRealtimeRecord();
    return;
  }
  if (realtimeInputStreamOpen) return;

  String text;
  xSemaphoreTake(proactiveMux, portMAX_DELAY);
  text = pendingProactiveText;
  pendingProactiveText = "";
  hasPendingProactive = false;
  xSemaphoreGive(proactiveMux);
  if (text.length() == 0) return;

  // Gemini Live accepts clientContent in camelCase. Its response audio needs
  // the same microphone-to-speaker I2S handoff as a voice-triggered response.
  String escaped = text;
  escaped.replace("\\", "\\\\");
  escaped.replace("\"", "\\\"");
  escaped.replace("\n", "\\n");
  String json = "{\"clientContent\":{\"turns\":[{\"role\":\"user\",\"parts\":[{\"text\":\"";
  json += escaped;
  json += "\"}]}],\"turnComplete\":true}}";
#ifndef REALTIME_API_WITH_TTS
  enterMutexAudio();
  M5.Mic.end();
  M5.Speaker.begin();
#endif
  speaking = true;
  lastServerMsgMs = millis();   // arm watchdog until the reply's turnComplete
  webSocket.sendTXT(json);
  Serial.printf("[Gemini] proactive sent: %s\n", text.c_str());
}

void GeminiLive::requestReconnect()
{
  reconnectRequest = true;
}

#endif  //REALTIME_API
