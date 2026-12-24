// Domain: web-frontend
#include "ui/diary/day_browsing_view.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "ui/address.hpp"
#include "ui/bar_charts.hpp"
#include "ui/diary/diary_place.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

constexpr std::size_t kHours = 24;
constexpr std::size_t kTopDomains = 12;
constexpr std::size_t kMaxSummaryUnits = 200;

std::vector<std::optional<double>> hours_of(const Json& counts) {
	std::vector<std::optional<double>> out(kHours, 0.0);
	for (std::size_t hour = 0; hour < std::min(kHours, counts.items().size()); ++hour) out[hour] = counts.items()[hour].as_number();
	return out;
}

//git のコミットや AI への指示を、種類を分けずに足したもの
std::vector<std::optional<double>> work_hours_of(const Json& activity) {
	std::vector<std::optional<double>> out(kHours, 0.0);
	for (const auto& [kind, counts] : activity.at("hourly").members()) {
		const std::vector<std::optional<double>> one = hours_of(counts);
		for (std::size_t hour = 0; hour < kHours; ++hour) out[hour] = *out[hour] + *one[hour];
	}
	return out;
}

Html hourly_chart(const Json& metrics) {
	std::vector<std::string> labels;
	for (std::size_t hour = 0; hour < kHours; ++hour) labels.push_back(std::to_string(hour));
	const std::array<Line, 2> lines = { Line{ "閲覧", hours_of(metrics.at("hourly_visits")) }, Line{ "開発活動", work_hours_of(metrics.at("activity")) } };
	return html(R"(<section class="panel wide"><h3>時間帯ごとのアクセスと開発活動</h3>{}<p class="muted">棒の高さは、それぞれのいちばん多い時間に合わせています。</p></section>)", column_chart(labels, lines, " 件"));
}

std::string domain_page(const std::string& domain) {
	return address("/ui/database/domain", { { "open", domain } });
}

std::string site_name(const Json& domain) {
	const std::string& name = domain.at("site_name").as_string();
	return name.empty() ? domain.at("domain").as_string() : name;
}

Html domain_bars(const Json& domains) {
	double total = 0;
	double rest = 0;
	for (std::size_t at = 0; at < domains.items().size(); ++at) {
		const double count = domains.items()[at].at("count").as_number();
		total += count;
		if (at >= kTopDomains) rest += count;
	}
	if (!(total > 0)) return empty_note("アクセスログなし");
	std::vector<Bar> bars;
	const auto add = [&](std::string label, double count, std::string link) {
		bars.push_back({ .label = std::move(label), .value = count, .text = grouped(count) + " 件 (" + fixed(count / total * 100, 1) + "%)", .link = std::move(link) });
	};
	for (std::size_t at = 0; at < std::min(kTopDomains, domains.items().size()); ++at) {
		const Json& domain = domains.items()[at];
		add(site_name(domain), domain.at("count").as_number(), domain_page(domain.at("domain").as_string()));
	}
	if (rest > 0) add("その他", rest, "");
	return bar_list(bars);
}

//辞書に説明のあるドメイン
Html domain_notes(const Json& domains) {
	Html items;
	for (std::size_t at = 0; at < std::min(kTopDomains, domains.items().size()); ++at) {
		const Json& domain = domains.items()[at];
		const std::string& description = domain.at("description").as_string();
		if (description.empty()) continue;
		const std::string& kind = domain.at("kind").as_string();
		items += html(R"(<li><strong>{}</strong> <span class="muted">{} · {} 時間帯</span> {}<p>{}</p></li>)",
			site_name(domain), domain.at("domain").as_string(), domain.at("active_hours").items().size(), kind.empty() ? Html() : badge(kind), description);
	}
	return items.empty() ? Html() : html(R"(<details><summary>どんなサイトか</summary><ul class="plain-list">{}</ul></details>)", items);
}

std::string list_page(const std::string& date, std::string_view name, std::string_view kind, std::size_t offset) {
	return address(std::string(kPath) + "/" + path_part(date) + "/" + std::string(name), { { "kind", kind }, { "offset", std::to_string(offset) } });
}

Html bookmark_item(const Json& bookmark) {
	const std::string& url = bookmark.at("url").as_string();
	const std::string& title = bookmark.at("title").as_string();
	const std::string& summary = bookmark.at("summary").as_string();
	const Json& count = bookmark.at("access_count");
	return html(R"(<li><a href="{}">{}</a> {}<div class="url">{}</div>{}</li>)", Link(address("/ui/database/bookmarks", { { "open", plain(bookmark.at("id")) } })), title.empty() ? url : title,
		js::truthy(count) ? badge("×" + plain(count)) : Html(), outside_link(url, url), summary.empty() ? Html() : html(R"(<p>{}</p>)", js::slice_units(summary, kMaxSummaryUnits)));
}

std::string_view dig_status(std::string_view status) {
	if (status == "done") return "";
	return status == "pending" ? " · 調査中" : status == "error" ? " · 失敗" : status;
}

Html dig_item(const Json& dig) {
	const std::string& summary = dig.at("summary").as_string();
	return html(R"(<li><a href="{}">{}</a> <span class="muted">{} 件{}</span>{}</li>)", Link(address("/ui/dig", { { "open", plain(dig.at("id")) } })), dig.at("query").as_string(),
		plain(dig.at("source_count")), dig_status(dig.at("status").as_string()), summary.empty() ? Html() : html(R"(<p>{}</p>)", summary));
}

Html rest_bar(const More& more, const Json& items) {
	return items.items().size() < more.total ? more_bar(more) : Html();
}

std::size_t total_of(const Json& total, const Json& items) {
	return total.is_number() ? static_cast<std::size_t>(total.as_number()) : items.items().size();
}

}

Html bookmark_list(BookmarkList kind, const std::string& date, const Json& items, std::size_t offset, std::size_t total) {
	const bool is_created = kind == BookmarkList::created;
	if (total == 0) return empty_note(is_created ? "新規ブックマークなし" : "再訪なし");
	const std::string_view id = is_created ? "created-bookmarks" : "accessed-bookmarks";
	Html rows;
	for (const Json& bookmark : items.items()) rows += bookmark_item(bookmark);
	const std::size_t shown = offset + items.items().size();
	const Html more = rest_bar({ .list = id, .next = list_page(date, "bookmarks", is_created ? "created" : "accessed", shown), .shown = shown, .total = total }, items);
	return html(R"(<ul id="{}" class="plain-list">{}</ul>{})", id, rows, more);
}

Html dig_list(const std::string& date, const Json& items, std::size_t offset, std::size_t total) {
	if (total == 0) return empty_note("この日のディグはなし");
	Html rows;
	for (const Json& dig : items.items()) rows += dig_item(dig);
	const std::size_t shown = offset + items.items().size();
	return html(R"(<ul id="day-digs" class="plain-list">{}</ul>{})", rows, rest_bar({ .list = "day-digs", .next = list_page(date, "digs", "", shown), .shown = shown, .total = total }, items));
}

Html browsing_view(const std::string& date, const Json& metrics) {
	const Json& domains = metrics.at("top_domains");
	const Json& bookmarks = metrics.at("bookmarks");
	const Json& created = bookmarks.at("created");
	const Json& accessed = bookmarks.at("accessed");
	const Json& digs = metrics.at("digs");
	return html(R"(<div class="materials">{}<section class="panel"><h3>よく見たドメイン</h3>{}{}</section><section class="panel"><h3>当日のディグ調査</h3>{}</section>
<section class="panel"><h3>新規ブックマーク</h3>{}</section><section class="panel"><h3>再訪したブックマーク</h3>{}</section></div>)",
		hourly_chart(metrics), domain_bars(domains), domain_notes(domains), dig_list(date, digs, 0, total_of(metrics.at("digs_total"), digs)),
		bookmark_list(BookmarkList::created, date, created, 0, total_of(bookmarks.at("created_total"), created)), bookmark_list(BookmarkList::accessed, date, accessed, 0, total_of(bookmarks.at("accessed_total"), accessed)));
}

}
