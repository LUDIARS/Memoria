// Domain: web-frontend
#include "ui/trends/saved_view.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>

#include "js/lower_case.hpp"
#include "ui/address.hpp"
#include "ui/chart.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/trends/trend_card.hpp"
#include "ui/words/word_list.hpp"

namespace memoria::server::ui::trend_screen {

using portus::Json;

namespace {

//名前と数の並びを、名前を押せる横棒にする
Html linked_bars(const Json& items, const char* name_key, const char* count_key, const char* path, const char* query) {
	std::vector<Bar> bars;
	for (const Json& item : items.items()) {
		const std::string& name = item.at(name_key).as_string();
		const double count = item.at(count_key).as_number();
		bars.push_back({ .label = name, .value = count, .text = grouped(count), .link = address(path, { { query, name } }) });
	}
	return bars.empty() ? empty_note("データなし") : bar_list(bars);
}

constexpr const char* kDomainPage = "/ui/database/domain";

}

Html timeline_card(const Visit& visit, const std::string& days) {
	std::vector<std::string> labels;
	std::vector<std::optional<double>> saves;
	std::vector<std::optional<double>> accesses;
	const Json items = trend_items(visit, "timeline", days);
	for (const Json& day : items.items()) {
		labels.push_back(month_and_day(day));
		saves.emplace_back(day.at("saves").as_number());
		accesses.emplace_back(day.at("accesses").as_number());
	}
	if (labels.empty()) return card("保存とアクセスの推移", "", empty_note("データなし"));
	const std::array<Line, 2> lines = { Line{ "新規保存", std::move(saves) }, Line{ "アクセス", std::move(accesses) } };
	return card("保存とアクセスの推移", "", line_chart(labels, lines, " 件"));
}

Html categories_card(const Visit& visit, const std::string& days) {
	return card("カテゴリごとの保存数", "名前を押すと、そのカテゴリのブックマークを開きます。", linked_bars(trend_items(visit, "categories", days), "category", "count", "/ui/database/bookmarks", "category"));
}

Html category_changes_card(const Visit& visit) {
	constexpr const char* kCompareDays = "7";
	Html rows;
	const Json changes = trend_items(visit, "category-diff", kCompareDays);
	for (const Json& change : changes.items()) {
		const double delta = change.at("delta").as_number();
		const double before = change.at("previous").as_number();
		const std::string now = grouped(change.at("current").as_number());
		rows += html(R"(<li><span>{}</span><span class="grow"></span><span class="muted">{}</span><strong class="{}">{}{}</strong></li>)", change.at("category").as_string(), before > 0 ? grouped(before) + " → " + now : "新規 " + now,
			delta > 0 ? "up" : delta < 0 ? "down" : "", delta > 0 ? "+" : "", grouped(delta));
	}
	return card("増えた・減ったカテゴリ", "直近の 7 日と、その前の 7 日の比較。", rows.empty() ? empty_note("データなし") : html(R"(<ul class="changes">{}</ul>)", rows));
}

Html keywords_card(const Visit& visit, const std::string& days) {
	constexpr double kSizes = 5;		//trends.css の .keyword.k0〜.k4
	const Json words = trend_items(visit, "keywords", days);
	const std::set<std::string> hidden = hidden_words(visit);
	double highest = 1;
	for (const Json& word : words.items()) highest = std::max(highest, word.at("count").as_number());
	Html out;
	for (const Json& word : words.items()) {
		if (hidden.contains(js::to_lower_case(word.at("word").as_string()))) continue;
		const double count = word.at("count").as_number();
		const int size = std::clamp(static_cast<int>(count / highest * kSizes), 0, static_cast<int>(kSizes) - 1);
		out += html(R"(<a class="keyword k{}" href="{}" data-part="popup">{} <small>{}</small></a> )", size, Link(address("/ui/words", { { "word", word.at("word").as_string() } })), word.at("word").as_string(), grouped(count));
	}
	return card("最近よく見ているキーワード", "アクセス履歴・ブックマーク・ディグ・辞書から抜き出した語。押すと、ディグや辞書への登録ができます。", out.empty() ? empty_note("データなし") : html(R"(<div class="keywords">{}</div>)", out));
}

Html domains_card(const Visit& visit, const std::string& days) {
	return card("よく開く、保存済みのドメイン", "", linked_bars(trend_items(visit, "domains", days), "domain", "hits", kDomainPage, "open"));
}

Html visited_domains_card(const Visit& visit, const std::string& days) {
	return card("よく訪れるサイト", "保存していないページも含みます。", linked_bars(trend_items(visit, "visit-domains", days), "domain", "visits", kDomainPage, "open"));
}

}
