// Domain: web-frontend
#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/ai/recommend_view.hpp"
#include "ui/ai/screens.hpp"
#include "ui/following.hpp"
#include "ui/parts.hpp"
#include "ui/refusal_words.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kApi = "/api/recommendations";
constexpr std::string_view kRefreshSeconds = "5";

bool is_bookmarked(const Visit& visit, const std::string& url) {
	const Json found = visit.get(address("/api/bookmarks", { { "q", url }, { "limit", "20" } }));
	return std::ranges::any_of(found.at("items").items(), [&](const Json& bookmark) { return bookmark.at("url").as_string() == url; });
}

std::set<std::string> bookmarked(const Visit& visit, const Json& items) {
	std::set<std::string> saved;
	for (const Json& item : items.items()) {
		const std::string& url = item.at("url").as_string();
		if (!url.empty() && is_bookmarked(visit, url)) saved.insert(url);
	}
	return saved;
}

Reply show(Visit& visit) {
	const Json state = visit.get(kApi);
	const Following making = follow(visit, state.at("running").as_bool(), "recommendation", "", kRefreshSeconds);
	return visit.show({ .tab = "ai", .sub = "recommend", .body = recommend_view(state, bookmarked(visit, open_items(state)), making), .styles = { "ai.css" }, .help = recommend_help() });
}

Reply run(Visit& visit) {
	send_in_words(visit, "POST", std::string(kApi) + "/run", Json::object({ { "force", visit.form().text("force") == "1" } }), { { "already_running", "もう分析が動いています" } });
	return visit.back(kRecommendPath, "分析を始めました");
}

Reply save(Visit& visit) {
	const Json answer = visit.send("POST", "/api/visits/bookmark", Json::object({ { "urls", Json::array({ visit.form().text("url") }) } }));
	const Json& result = answer.at("results").items().front();
	if (result.find("error")) throw std::invalid_argument("保存できませんでした: " + result.at("error").as_string());
	return visit.back(kRecommendPath, result.at("status").as_string() == "duplicate" ? "もう登録してあります" : "保存しました。要約ができるまで少し待ってください");
}

Reply show_not_useful_form(Visit& visit) {
	const std::string url = visit.query("url");
	const Json items = visit.get(kApi).at("items");
	const auto found = std::ranges::find_if(items.items(), [&](const Json& item) { return item.at("url").as_string() == url; });
	const std::string title = found == items.items().end() ? "" : found->at("title").as_string();
	return visit.show({ .tab = "ai", .sub = "recommend", .popup = popup_box("参考にならない", kRecommendPath, not_useful_form(title.empty() ? url : title, url)), .styles = { "ai.css" } });
}

Reply mark_not_useful(Visit& visit) {
	const Form& form = visit.form();
	const std::string reason = form.trimmed("reason");
	if (reason.empty()) throw std::invalid_argument("判断基準を入力してください");
	visit.send("POST", std::string(kApi) + "/not-useful", Json::object({ { "title", form.text("title") }, { "url", form.text("url") }, { "reason", reason } }));
	return visit.back(kRecommendPath, "参考にならないリストに入れました");
}

}

void add_recommend_screens(Screens& screens) {
	const std::string path = kRecommendPath;
	screens.show(path, show);
	screens.act(path + "/run", run);
	screens.act(path + "/save", save);
	screens.show(path + "/not-useful", show_not_useful_form);
	screens.act(path + "/not-useful", mark_not_useful);
}

}
