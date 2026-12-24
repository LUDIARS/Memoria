// Domain: line-integration
#include "line/client.hpp"

#include <utility>

#include <portus/text.hpp>

#include "js/text.hpp"
#include "net/known_service.hpp"

namespace memoria::server::line {

using portus::Json;

namespace {

constexpr std::size_t kMaxMessages = 5;			//1 度に送れる数
constexpr std::size_t kMaxDetailUnits = 300;

}

std::vector<std::string> split_text(const std::string& text, std::size_t limit) {
	std::vector<std::string> parts;
	std::string rest = text;
	while (parts.size() < kMaxMessages && !rest.empty()) {
		std::size_t end = js::slice_units(rest, limit).size();
		if (end < rest.size()) {
			const std::size_t line_end = rest.rfind('\n', end);
			if (line_end != std::string::npos && portus::utf16_length(rest.substr(0, line_end)) > limit / 2) end = line_end;
		}
		parts.push_back(rest.substr(0, end));
		rest.erase(0, end);
		if (rest.starts_with('\n')) rest.erase(0, 1);
	}
	return parts;
}

Api line_api(const EnvLookup& env, runtime::StopFlag stop) {
	return { net::service_base(env, "MEMORIA_LINE_API_BASE", "https://api.line.me"), std::move(stop) };
}

PushResult push_text(const Api& api, const Settings& settings, const std::string& text) {
	if (settings.token.empty()) return { false, "LINE のチャネルアクセストークンが未設定です" };
	if (settings.to.empty()) return { false, "LINE の送り先 ID が未設定です" };
	Json messages = Json::array();
	for (const std::string& part : split_text(text)) messages.push_back(Json::object({ { "type", "text" }, { "text", part } }));
	if (messages.items().empty()) return { false, "送る本文が空です" };

	net::ServiceCall call;
	call.url = api.base + "/v2/bot/message/push";
	call.headers = { { "Authorization", "Bearer " + settings.token } };
	call.body = Json::object({ { "to", settings.to }, { "messages", std::move(messages) } });
	const portus::FetchResponse response = net::call_service(call, api.stop);
	if (response.ok()) return { true, {} };
	const std::string detail = js::slice_units(portus::utf8_decode_lossy(response.body), kMaxDetailUnits);
	return { false, std::string(portus::ecma_trim("LINE が " + std::to_string(response.status) + " を返しました " + detail)) };
}

}
