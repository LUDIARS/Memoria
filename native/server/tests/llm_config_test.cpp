// Domain: ai-hub
#include "llm/llm_config.hpp"

#include "llm/codex_events.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

llm::Config load(std::map<std::string, std::string, std::less<>> values) {
	return llm::load_config(settings::Values(std::move(values)), [](const char*) { return std::nullopt; });
}

}

TEST(llm_config_mask, "LLM の設定: 鍵そのものは画面へ返さない") {
	const std::string view = llm::masked_view(load({ { "llm.openai.api_key", "dummy-openai" }, { "llm.gamma.api_key", "dummy-gamma" } })).dump();
	CHECK(view.find("dummy") == std::string::npos);
	CHECK(view.find(R"("openai_api_key":"***")") != std::string::npos);
	CHECK(view.find(R"("gamma_api_key_set":true)") != std::string::npos);
}

TEST(llm_config_patch, "LLM の設定: 伏せたまま返ってきた鍵は変えず、null は消す") {
	const settings::Patch patch = llm::config_patch(Json::parse(R"({"openai_api_key":"***","gamma_api_key":null,"tasks":{"dig":{"provider":"codex"}}})"));
	CHECK(!patch.contains("llm.openai.api_key"));
	CHECK(patch.at("llm.gamma.api_key") == std::nullopt);
	CHECK(patch.at("llm.dig.provider") == "codex");
	CHECK_EQ(patch.size(), std::size_t{ 2 });
}

TEST(codex_last_message, "codex の出力: 最後の assistant の返事だけを取り出す") {
	CHECK_STR(llm::last_codex_message("log\n{\"message\":{\"role\":\"assistant\",\"content\":\"first\"}}\n"
		"{\"message\":{\"role\":\"user\",\"content\":\"no\"}}\n"
		"{\"payload\":{\"message\":{\"role\":\"assistant\",\"content\":[{\"text\":\"final\"},{\"text\":\"answer\"}]}}}\n{\"type\":\"turn.completed\"}\n"), "final\nanswer");
	CHECK_STR(llm::last_codex_message("plain response"), "plain response");
	CHECK_STR(llm::last_codex_message(""), "");
}
