// Domain: web-frontend
#include "ui/trends/screens.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "ui/address.hpp"
#include "ui/parts.hpp"
#include "ui/trends/day_life_view.hpp"
#include "ui/trends/saved_view.hpp"

namespace memoria::server::ui {

using portus::Reply;

namespace {

using namespace trend_screen;

constexpr const char* kPath = "/ui/trends";
constexpr const char* kCommitsPath = "/ui/trends/commits";
constexpr std::array kRanges = std::to_array<Choice>({ { "7", "過去 7 日" }, { "30", "過去 30 日" }, { "90", "過去 90 日" }, { "365", "過去 1 年" } });

//選べる期間のほかは、7 日とみなす
std::string days_of(const Visit& visit) {
	const std::string asked = visit.query("days");
	return std::string(std::ranges::any_of(kRanges, [&](const Choice& range) { return range.value == asked; }) ? std::string_view(asked) : kRanges.front().value);
}

Html help() {
	return html(R"(<h3>📊 傾向</h3>
<h4>このタブで何ができるか</h4>
<p>「最近、 自分はどんなジャンルをよく見ているか」 がグラフで分かります。</p>
<h4>使い方</h4>
<ul><li>上のセレクトで集計期間を切替 (7 日 / 30 日 / 90 日 / 1 年)</li>
<li>「増えた・減ったカテゴリ」 で前の週との差が分かるので、 新しい話題に気づける</li>
<li>サイト / よく出る言葉 / 歩いた時間も同じ期間で見られる</li></ul>)");
}

Reply show_page(const Visit& visit, const Html& body) {
	return visit.show({ .tab = "trends", .body = body, .styles = { "bar-charts.css", "trends.css" }, .help = help() });
}

Reply show(Visit& visit) {
	const std::string days = days_of(visit);
	Html cards = timeline_card(visit, days);
	cards += work_hours_card(visit, days);
	cards += walking_cards(visit, days);
	cards += categories_card(visit, days);
	cards += category_changes_card(visit);
	cards += keywords_card(visit, days);
	cards += domains_card(visit, days);
	cards += visited_domains_card(visit, days);
	return show_page(visit, html(R"(<form class="toolbar" method="get" action="{}" data-auto data-part="trend-cards"><span>保存や閲覧のまとめ</span><span class="grow"></span>
<select name="days" aria-label="期間">{}</select></form><div id="trend-cards" class="trend-cards">{}<div id="trend-commits" data-load="{}"></div></div>)",
		Link(kPath), choices(kRanges, days), cards, address(kCommitsPath, { { "days", days } })));
}

Reply show_commits(Visit& visit) {
	return show_page(visit, commits_card(visit, days_of(visit)));
}

}

void add_trend_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.show(kCommitsPath, show_commits);
}

}
