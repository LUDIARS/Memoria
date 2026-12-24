// Domain: web-frontend
#include "ui/rss/screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "ui/format.hpp"
#include "ui/rss/news_page.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

Reply refresh_all(Visit& visit) {
	const Json done = visit.send("POST", "/api/rss/refresh");
	if (done.at("skipped").as_bool()) return visit.back(rss_screen::kPath, "ほかの取得が動いています。少し待ってからやり直してください");
	return visit.back(rss_screen::kPath, "取得しました: " + plain(done.at("feeds")) + " フィード / 新着 " + plain(done.at("newArticles")) + " 件 / 採点 " + plain(done.at("scored")) + " 件");
}

}

void add_rss_screens(Screens& screens) {
	screens.act(std::string(rss_screen::kPath) + "/refresh", refresh_all);
	rss_screen::add_digest_screens(screens);
	rss_screen::add_article_screens(screens);
	rss_screen::add_feed_screens(screens);
	rss_screen::add_interest_screens(screens);
	rss_screen::add_settings_screens(screens);
}

}
