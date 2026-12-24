// Domain: web-frontend
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/ai/article_place.hpp"
#include "ui/ai/article_view.hpp"
#include "ui/ai/screens.hpp"
#include "ui/ai/tag_filter.hpp"
#include "ui/links.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;
using portus::Reply;

namespace {

std::string api_of(const std::string& id) {
	return "/api/ai/articles/" + path_part(id);
}

Reply show_place(const Visit& visit, const ArticlePlace& place, const Html& note = {}) {
	const Json articles = visit.get(place.api_address()).at("articles");
	const std::optional<Json> opened = place.opened.empty() ? std::nullopt : visit.find(api_of(place.opened));
	return visit.show({
		.tab = "ai", .sub = "articles", .body = html("{}{}", article_filter(place, visit.get("/api/ai/tags")), article_list(place, articles)),
		.detail = opened ? article_detail(place, opened->at("article"), note) : Html(), .styles = { "ai.css" },
	});
}

Reply show(Visit& visit) {
	return show_place(visit, ArticlePlace::read(visit));
}

//登録先へのリンクを中に出すので、移らずに答える
Reply send_to_tabula(Visit& visit) {
	const std::string id = visit.variable("id");
	const Json sent = visit.send("POST", api_of(id) + "/transcribe", Json::object());
	return show_place(visit, ArticlePlace{}.with_opened(id), html(R"(<p>{}</p>)", outside_link(sent.at("url").as_string(), "登録済み — Tabula で開く ↗")));
}

}

void add_article_screens(Screens& screens) {
	screens.show(kArticlePath, show);
	screens.act(std::string(kArticlePath) + "/{id}/tabula", send_to_tabula);
}

}
