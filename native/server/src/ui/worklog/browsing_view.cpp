// Domain: web-frontend
#include "ui/worklog/browsing_view.hpp"

#include <cstddef>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"
#include "ui/record_address.hpp"
#include "ui/worklog/log_page.hpp"

namespace memoria::server::ui::worklog_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr std::size_t kPageSize = 100;
constexpr const char* kMostVisits = "2000";		//API の上限

std::string domain_page(const std::string& domain) {
	return address("/ui/database/domain", { { "open", domain } });
}

//辞書にあれば、その画面へのリンク。無ければ、登録のボタン
Html domain_mark(const std::string& domain, bool is_known) {
	if (domain.empty()) return {};
	if (is_known) return html(R"(<a class="muted" href="{}">{}</a>)", Link(domain_page(domain)), domain);
	return html(R"(<span class="muted">{}</span> {})", domain, action_button({ .action = path_of("browsing") + "/register", .label = "登録", .style = "ghost small", .fields = { { "domain", domain } } }));
}

std::string times(const Json& count) {
	return count.as_number() > 1 ? "×" + plain(count) : "";
}

const std::string& name_of(const Json& page) {
	const std::string& title = page.at("title").as_string();
	return title.empty() ? page.at("url").as_string() : title;
}

Html page_row(const Json& page) {
	return html(R"(<li><span class="time">{}</span> {}{} <span class="muted">{}</span><div>{}</div></li>)", clock(page.at("last_seen_at")), page.at("is_bookmarked").as_bool() || page.at("is_bookmarked").as_number() > 0 ? badge("★ 保存済み") : Html(),
		domain_mark(page.at("domain").as_string(), !page.at("catalog").is_null()), times(page.at("visit_count")), outside_link(page.at("url").as_string(), name_of(page)));
}

Html bookmark_row(const Json& bookmark) {
	const std::string& url = bookmark.at("url").as_string();
	return html(R"(<li><span class="time">{}</span> <span class="muted">{}</span> <a href="{}">{}</a><div class="url">{}</div></li>)", clock(bookmark.at("last_seen_at")), times(bookmark.at("visit_count")),
		Link(record_address("bookmark", plain(bookmark.at("id")))), name_of(bookmark), outside_link(url, url));
}

Html domain_row(const Json& domain) {
	return html(R"(<li>{} <span class="muted">{} ページ / {} 回</span></li>)", domain_mark(domain.at("domain").as_string(), !domain.at("catalog_status").is_null()), plain(domain.at("pages")), plain(domain.at("visits")));
}

Html rows_or(const Json& items, Html (*row)(const Json&), std::string_view nothing) {
	Html rows;
	for (const Json& item : items.items()) rows += row(item);
	return rows.empty() ? empty_note(nothing) : html(R"(<ul class="rows">{}</ul>)", rows);
}

Html pages_list(const std::string& date, const Json& pages, std::size_t offset) {
	if (pages.items().empty()) return empty_note("この日のページ閲覧の記録はありません。");
	const Slice slice = slice_of(pages, offset, kPageSize);
	Html rows;
	for (const Json& page : slice.items) rows += page_row(page);
	const std::string next = address(path_of("browsing"), { { "date", date }, { "offset", std::to_string(slice.end) } });
	return html(R"(<ul id="log-pages" class="rows">{}</ul>{})", rows, more_bar({ .list = "log-pages", .next = next, .shown = slice.end, .total = slice.total }));
}

}

Reply show_browsing(Visit& visit) {
	const std::string date = asked_date(visit);
	const Json found = visit.get(address("/api/worklog/browsing", { { "date", date }, { "visit_limit", kMostVisits } }));
	const Json& revisits = found.at("revisits");
	const Json& domains = found.at("top_domains");
	const std::string summary = plain(found.at("total_pages")) + " ページ / " + plain(found.at("total_visits")) + " 回 · また開いたブックマーク " + std::to_string(revisits.items().size()) + " · ドメイン " + std::to_string(domains.items().size());
	const Html body = html(R"(<div class="halves"><section class="panel"><h3>見たページ</h3>{}</section>
<div><section class="panel"><h3>また開いたブックマーク</h3>{}</section><section class="panel"><h3>よく見たドメイン</h3>{}</section></div></div>)",
		pages_list(date, found.at("visits"), offset_of(visit.query("offset"))), rows_or(revisits, bookmark_row, "この日にまた開いたブックマークはありません。"), rows_or(domains, domain_row, "記録はありません。"));
	return show_day(visit, { "browsing", date, summary, body });
}

Reply register_domain(Visit& visit) {
	const std::string domain = visit.form().trimmed("domain");
	visit.send("POST", "/api/domains/" + path_part(domain) + "/regenerate");
	return visit.back(path_of("browsing"), "「" + domain + "」を辞書に入れました。分類には少し時間が掛かります");
}

}
