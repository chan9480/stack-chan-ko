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
        self.assertIn('provider: ""', sample)


if __name__ == "__main__":
    unittest.main()
