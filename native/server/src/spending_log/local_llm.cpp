// Domain: spending-log
#include "spending_log/local_llm.hpp"

#include <stdexcept>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "net/known_service.hpp"
#include "spending_log/loopback_url.hpp"

namespace memoria::server::spending_log {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 180'000;
constexpr int kMaxTokens = 4096;		//考えてから答えるモデルの分も見込む
constexpr LoopbackRefusals kRefusals{
	.not_a_url = "spending_advice.local_llm_base_url は絶対 URL である必要があります",
	.not_http = "spending_advice.local_llm_base_url は http / https のみ許可されます",
	.not_loopback = "消費傾向の助言はローカル LLM 限定です (loopback アドレスのみ許可)",
};

//base の下の chat/completions。相手 (origin) は変わらない
std::string chat_url(const net::WebUrl& base) {
	return base.origin() + base.pathname + (base.pathname.ends_with('/') ? "" : "/") + "chat/completions";
}

Json message(const char* role, const std::string& content) {
	return Json::object({ { "role", role }, { "content", content } });
}

std::string answer_text(const Json& payload) {
	const Json& choices = js::property(payload, "choices");
	if (choices.items().empty()) return "";
	const Json& content = choices.items().front().at("message").at("content");
	if (content.is_null()) return "";
	if (!content.is_string()) throw std::runtime_error("payload.choices?.[0]?.message?.content?.trim is not a function");
	return js::trimmed(content);
}

}

void require_local_llm_url(const std::string& written) {
	(void)parse_loopback_url(written, kRefusals);
}

LocalAnswer ask_local_llm(const LocalRequest& request, const runtime::StopFlag& stop) {
	const net::WebUrl base = parse_loopback_url(request.base_url, kRefusals);
	if (portus::ecma_trim(request.model).empty()) throw std::runtime_error("ローカル LLM のモデル名が未設定です (spending_advice.local_llm_model)");
	const portus::FetchResponse response = net::call_service({
		.url = chat_url(base),
		.headers = { { "Accept", "application/json" } },
		.body = Json::object({ { "model", request.model }, { "max_tokens", kMaxTokens },
			{ "messages", Json::array({ message("system", request.system_prompt), message("user", request.user_prompt) }) } }),
		.timeout_ms = kTimeoutMs,
	}, stop);
	//本文には依頼文が写っていることがあるので、状態だけを出す
	if (!response.ok()) throw std::runtime_error("ローカル LLM の呼び出しに失敗しました (HTTP " + std::to_string(response.status) + ")");
	std::string text = answer_text(net::service_json(response));
	if (text.empty()) throw std::runtime_error("ローカル LLM が空の応答を返しました");
	return { std::move(text), "ローカル LLM (" + base.host() + ")" };
}

}
