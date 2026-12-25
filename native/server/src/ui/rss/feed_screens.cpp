// Domain: web-frontend
#include <optional>
#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/refusal_words.hpp"
#include "ui/rss/feed_view.hpp"
#include "ui/rss/news_page.hpp"
#include "ui/rss/screens.hpp"

namespace memoria::server::ui::rss_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr RefusalWord kBadUrl{ "valid http(s) url required", "http(s) の URL を入力してください" };
constexpr RefusalWord kPrivateUrl{ "url not allowed (internal/private address)", "この端末やまわりの機械の中の番地は登録できません" };

Reply show_feeds(const Visit& visit, const FoundFeeds& found) {
	return show_view(visit, "feeds", feed_view(visit, visit.get("/api/rss/feeds").at("items"), visit.get("/api/rss/presets").at("items"), found));
}

Reply show(Visit& visit) {
	return show_feeds(visit, {});
}

std::string api_of(const Visit& visit) {
	return "/api/rss/feeds/" + path_part(visit.variable("id"));
}

Reply add(Visit& visit) {
	const std::string url = visit.form().trimmed("url");
	if (url.empty()) throw std::invalid_argument("フィードの URL を入力してください");
	Json body = Json::object({ { "url", url } });
	for (const char* const name : { "kind", "category" }) {
		if (const std::string value = visit.form().trimmed(name); !value.empty()) body.set(name, value);
	}
	send_in_words(visit, "POST", "/api/rss/feeds", body, { kBadUrl, kPrivateUrl, { "already registered", "このフィードは、もう登録してあります" } });
	return visit.go(view_address("feeds"), "登録しました。記事を取りに行っています");
}

//見つけたものはどこにも残らないので、移らずに答える
Reply find(Visit& visit) {
	const std::string site = visit.form().trimmed("site");
	if (site.empty()) throw std::invalid_argument("サイトの URL を入力してください");
	return show_feeds(visit, { site, send_in_words(visit, "POST", "/api/rss/discover", Json::object({ { "url", site } }), { kBadUrl, kPrivateUrl }).at("items") });
}

Reply enable(Visit& visit) {
	const bool is_enabled = visit.form().text("enabled") == "1";
	visit.send("PATCH", api_of(visit), Json::object({ { "enabled", is_enabled } }));
	return visit.go(view_address("feeds"), is_enabled ? "また取りに行きます" : "取りに行くのを休みます");
}

Reply refresh(Visit& visit) {
	visit.send("POST", api_of(visit) + "/refresh", Json::object());
	return visit.go(view_address("feeds"));
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return visit.go(view_address("feeds"), "削除しました");
}

}

void add_feed_screens(Screens& screens) {
	const std::string path = view_address("feeds");
	screens.show(path, show);
	screens.act(path + "/add", add);
	screens.act(path + "/find", find);
	screens.act(path + "/{id}/enable", enable);
	screens.act(path + "/{id}/refresh", refresh);
	screens.act(path + "/{id}/delete", erase);
}

}
