// Domain: web-frontend
#include "ui/packets/answer_views.hpp"

#include <array>
#include <string_view>

#include "ui/format.hpp"
#include "ui/packets/packet_place.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::packet_screen {

using portus::Json;

namespace {

constexpr std::string_view kUnknown = "Unknown";
constexpr std::array kCategories = std::to_array<Choice>({
	{ "system", "OS" }, { "browser", "ブラウザ" }, { "messaging", "メッセージ" }, { "vpn", "VPN" }, { "antivirus", "ウイルス対策" }, { "dev-tool", "開発の道具" }, { "sync", "同期" }, { "ai", "AI" }, { "gaming", "ゲーム" }, { "other", "そのほか" },
});

std::string category_name(const std::string& category) {
	for (const Choice& known : kCategories) {
		if (known.value == category) return std::string(known.label);
	}
	return category;
}

std::string confidence(const Json& answer) {
	constexpr double kPercent = 100;
	return "確かさ " + fixed(answer.at("confidence").as_number() * kPercent, 0) + "%";
}

}

Html no_answer() {
	return html(R"(<div id="packet-answer"></div>)");
}

Html endpoint_answer(const std::string& key, const Json& answer) {
	const std::string& name = answer.at("name").as_string();
	const bool is_known = name != kUnknown;
	const Html save = is_known ? action_button({ .action = std::string(kPath) + "/register", .label = "この名前で登録", .fields = { { "key", key }, { "note", name } }, .part = "packets detail" }) : Html();
	return html(R"(<div id="packet-answer" class="answer"><p><b>{}</b> <span class="muted">{}</span></p><p>{}</p>{}</div>)", is_known ? name : "分かりませんでした", confidence(answer), answer.at("reasoning").as_string(), save);
}

Html process_answer(const Json& answer) {
	const std::string& product = answer.at("product").as_string();
	const std::string& vendor = answer.at("vendor").as_string();
	return html(R"(<div id="packet-answer" class="answer"><p><b>{}</b> <span class="muted">{}</span></p><dl class="facts"><dt>作り手</dt><dd>{}</dd><dt>種類</dt><dd>{}</dd><dt>ふだんの通信</dt><dd>{}</dd></dl><p>{}</p></div>)",
		product == kUnknown ? "分かりませんでした" : product, confidence(answer), vendor.empty() ? std::string(kNothing) : vendor, category_name(answer.at("category").as_string()),
		answer.at("expected_behavior").as_string(), answer.at("description").as_string());
}

Html no_inspection() {
	return html(R"(<div id="packet-inside"></div>)");
}

Html inspection_result(const Json& result) {
	const Json& item = result.at("item");
	const std::string& error = item.at("error").as_string();
	const std::string& text = item.at("text").as_string();
	const Html failure = error.empty() ? Html() : html(R"(<p class="failure">{}</p>)", error);
	const Html inside = text.empty() ? Html() : html(R"(<pre class="packet-text" tabindex="0">{}</pre>)", text);
	return html(R"(<div id="packet-inside" class="answer"><p><b>{}</b> <span class="muted">{} 個のパケット・{}{}</span></p>{}{}</div>)", item.at("target").as_string(), plain(item.at("packets")),
		date_time(item.at("finished_at")), result.at("cached").as_bool() ? " (前に取ったもの)" : "", failure, inside);
}

}
