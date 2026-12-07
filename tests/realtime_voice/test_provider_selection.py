import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


class RealtimeProviderContractTests(unittest.TestCase):
    def test_factory_keeps_openai_and_gemini_live_separate(self):
        source = (ROOT / "firmware/src/llm/RealtimeLLMFactory.cpp").read_text()
        self.assertIn('provider == "openai"', source)
        self.assertIn("new RealtimeChatGPT(param)", source)
        self.assertIn('provider == "gemini"', source)
        self.assertIn("new GeminiLive(param)", source)

    def test_voice_provider_uses_aiservice_key(self):
        source = (ROOT / "firmware/src/Robot.cpp").read_text()
        self.assertIn("llm_param.api_key = api_key->ai_service", source)
        self.assertIn("createRealtimeLLMProvider(provider, llm_param)", source)

    def test_provider_setting_preserves_legacy_type_fallback(self):
        config = (ROOT / "firmware/src/StackchanExConfig.cpp").read_text()
        robot = (ROOT / "firmware/src/Robot.cpp").read_text()
        sample = (ROOT / "Copy-to-SD/app/AiStackChanEx/SC_ExConfig.yaml").read_text()
        self.assertIn('doc["llm"]["provider"]', config)
        self.assertIn('llm_type == LLM_TYPE_GEMINI) provider = "gemini"', robot)
        self.assertIn('provider: "gemini"', sample)

    def test_listening_is_toggled_by_head_double_tap_not_screen_tap(self):
        # stack-chan-ko: a screen tap only makes Stack-chan look at the touch;
        # a head double tap starts/stops listening (and cuts off speech).
        source = (ROOT / "firmware/src/mod/AiStackChan/RealtimeAiMod.cpp").read_text()
        screen = source.split("void RealtimeAiMod::display_touched", 1)[1].split("\n}\n", 1)[0]
        head = source.split("void RealtimeAiMod::head_double_tapped", 1)[1].split("\n}\n", 1)[0]
        self.assertNotIn("toggleRealtimeRecord", screen)
        self.assertIn("toggleRealtimeRecord();", head)
        self.assertIn("requestInterrupt();", head)

    def test_stopping_capture_flushes_live_audio(self):
        base = (ROOT / "firmware/src/llm/RealtimeLLMBase.cpp").read_text()
        gemini = (ROOT / "firmware/src/llm/Gemini/GeminiLive.cpp").read_text()
        gemini_header = (ROOT / "firmware/src/llm/Gemini/GeminiLive.h").read_text()
        header = (ROOT / "firmware/src/llm/RealtimeLLMBase.h").read_text()
        self.assertIn("bool realtimeInputStreamOpen;", header)
        self.assertIn("endRealtimeInputStream();", base)
        self.assertIn("virtual void endRealtimeInputStream();", gemini_header)
        self.assertIn("audioStreamEnd", gemini)

    def test_gemini_tool_calls_serialize_object_args_and_reply_to_all_calls(self):
        source = (ROOT / "firmware/src/llm/Gemini/GeminiLive.cpp").read_text()
        self.assertIn("for (JsonObject call : calls)", source)
        self.assertIn('serializeJson(call["args"], args);', source)
        self.assertIn('response["name"] = name;', source)
        self.assertIn('response["id"] = callId;', source)
        self.assertNotIn('functionCalls"][0]["args"].as<String()', source)

    def test_gemini_audio_declares_pcm_sample_rate_and_turn_silence(self):
        source = (ROOT / "firmware/src/llm/Gemini/GeminiLive.cpp").read_text()
        base = (ROOT / "firmware/src/llm/RealtimeLLMBase.h").read_text()
        live_test = (ROOT / "tests/realtime_voice/test_gemini_live.py").read_text()
        self.assertIn("audio/pcm;rate=16000", source)
        self.assertIn('"disabled\\": false', source)
        self.assertIn('"silenceDurationMs\\": 800', source)
        self.assertIn("#define RT_REC_LENGTH       (2000)", base)
        self.assertIn('ROBOT_PCM_MIME_TYPE = "audio/pcm;rate=16000"', live_test)
        self.assertIn("ROBOT_PCM_SAMPLES_PER_CHUNK = 2000", live_test)

    def test_gemini_handles_text_and_binary_responses_and_every_audio_part(self):
        source = (ROOT / "firmware/src/llm/Gemini/GeminiLive.cpp").read_text()
        self.assertIn("case WStype_TEXT:\n\t\tcase WStype_BIN:", source)
        self.assertIn('as<JsonArray>()', source)
        self.assertIn('part["inlineData"]["data"]', source)
        self.assertIn('if(!p_this->msgDoc["serverContent"]["turnComplete"].isNull())', source)

    def test_gemini_queues_all_shared_proactive_speech_calls(self):
        header = (ROOT / "firmware/src/llm/Gemini/GeminiLive.h").read_text()
        source = (ROOT / "firmware/src/llm/Gemini/GeminiLive.cpp").read_text()
        self.assertIn("void pushUserText(const String& text) override;", header)
        self.assertIn("void onWebSocketTick() override;", header)
        self.assertIn('\\"clientContent\\"', source)
        self.assertIn('\\"turnComplete\\"', source)
        self.assertIn("realtimeInputStreamOpen", source)
        self.assertIn("M5.Speaker.begin();", source)

    def test_gemini_tls_trusts_the_google_ca_bundle(self):
        roots = (ROOT / "firmware/src/rootCA/rootCAgoogleGemini.h").read_text()
        self.assertIn("https://pki.goog/roots.pem", roots)
        self.assertGreaterEqual(roots.count("BEGIN CERTIFICATE"), 20)


if __name__ == "__main__":
    unittest.main()
