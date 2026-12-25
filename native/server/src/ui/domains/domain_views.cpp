// Domain: web-frontend
#include "ui/domains/domain_views.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "ui/address.hpp"
#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::domain_screen {

using portus::Json;

namespace {

constexpr std::size_t kPageSize = 60;
constexpr std::size_t kSnippetUnits = 320;
constexpr std::string_view kPendingRefresh = "4";

std::string place_address(const std::string& search, const std::string& opened, std::size_t offset = 0) {
	return address(kPath, { { "q", search }, { "offset", offset > 0 ? std::to_string(offset) : "" }, { "open", opened } });
}

Following classification(const Visit& visit, const Json& domain) {
	return follow(visit, domain.at("status") == Json("pending"), "domain-classify", domain.at("domain").as_string(), kPendingRefresh);
}

Html status_badge(const Json& domain) {
	const std::string& status = domain.at("status").as_string();
	if (status == "pending") return badge("分類中", "busy");
	if (status == "error") return badge("分類失敗", "bad");
	return {};
}

std::string snippet(const Json& domain) {
	const std::string description = js::trimmed(domain.at("description"));
	const std::string can_do = js::trimmed(domain.at("can_do"));
	const std::string gap = !description.empty() && !can_do.empty() ? "\n\n" : "";
	return js::slice_units(description + gap + (can_do.empty() ? "" : "できること:\n" + can_do), kSnippetUnits);
}

Html card(const Visit& visit, const Json& domain, const std::string& search) {
	const Following waiting = classification(visit, domain);
	const std::string& name = domain.at("domain").as_string();
	const std::string& site_name = domain.at("site_name").as_string();
	const std::string& kind = domain.at("kind").as_string();
	const Html labels = html(R"({}{}{})", status_badge(domain), kind.empty() ? Html() : badge(kind), js::truthy(domain.at("domain_private")) ? badge("日記では非表示") : Html());
	return html(R"(<article id="domain-{}" class="card" data-refresh="{}" data-chain="{}"><h3><a class="cover" href="{}" data-part="detail">{}</a></h3><div class="url">{}</div><p class="summary">{}</p><div>{}</div><div class="foot"><span>本日 {} / 週 {}</span></div></article>)",
		name, waiting.seconds, waiting.chains, Link(place_address(search, name)), site_name.empty() ? name : site_name, name, snippet(domain), labels, plain(domain.at("visits_today")), plain(domain.at("visits_week")));
}

Html stat(const std::string& value, std::string_view label) {
	return html(R"(<div><b>{}</b><span>{}</span></div>)", value, label);
}

std::string visits(const Json& row, const char* period) {
	const std::string count = plain(row.at(period));
	return count.empty() ? "0" : count;
}

std::string status_name(const std::string& status) {
	return status == "pending" ? "分類中" : status == "error" ? "失敗" : status == "done" ? "済み" : status;
}

//分類を待つ間も、書きかけの欄を消さないよう、ここだけを取り直す
Html stats_part(const Visit& visit, const Json& domain, const Json& row) {
	const Following waiting = classification(visit, domain);
	const std::string& error = domain.at("error").as_string();
	return html(R"(<section id="domain-stats" data-refresh="{}" data-chain="{}"><div class="stats">{}{}{}{}{}</div>{}</section>)", waiting.seconds, waiting.chains, stat(visits(row, "visits_today"), "本日"), stat(visits(row, "visits_week"), "過去7日"), stat(visits(row, "visits_total"), "累計"),
		stat(js::truthy(domain.at("user_edited")) ? "✓" : "-", "編集済み"), stat(status_name(domain.at("status").as_string()), "状態"), error.empty() ? Html() : html(R"(<p class="failure">{}</p>)", error));
}

Html private_part(const Json& domain, const std::string& base) {
	const bool is_private = js::truthy(domain.at("domain_private"));
	return html(R"(<div id="domain-private" class="actions"><span>{}</span>{}</div>)", is_private ? "日記のドメイン欄には出していません" : "日記のドメイン欄に出しています",
		action_button({ .action = base + "/private", .label = is_private ? "日記に出す" : "日記では出さない", .style = "ghost small", .fields = { { "private", is_private ? "0" : "1" } }, .part = "domain-private" }));
}

Html edit_form(const Json& domain, const std::string& base, const std::string& name) {
	return html(R"(<form class="foundation-form" method="post" action="{}" data-part="domain-{}? detail"><label class="field">サイト名<input type="text" name="site_name" value="{}" placeholder="サービス名 / プロダクト名"></label>
<label class="field">概要<textarea name="description" rows="3" placeholder="このドメインの 1〜2 文の説明">
{}</textarea></label><label class="field">できること<textarea name="can_do" rows="4" placeholder="- できること1">
{}</textarea></label><label class="field">種類<input type="text" name="kind" value="{}" placeholder="例: ドキュメント / SaaS / ブログ"></label>
<label class="field">メモ<textarea name="notes" rows="3" placeholder="自分用のメモ">
{}</textarea></label><div class="actions"><button data-while="保存中…">保存</button></div></form>)", Link(base + "/save"), name, domain.at("site_name").as_string(), domain.at("description").as_string(), domain.at("can_do").as_string(), domain.at("kind").as_string(), domain.at("notes").as_string());
}

}

Html list_view(const Visit& visit, const Json& found) {
	const std::string search = visit.query("q");
	const Slice slice = slice_of(found.at("items"), offset_of(visit.query("offset")), kPageSize);
	Html cards;
	for (const Json& domain : slice.items) cards += card(visit, domain, search);
	const Html nothing = slice.total > 0 ? Html() : empty_note(search.empty() ? "ドメインの辞書はまだ空です。アクセスの記録ができると、自動で追加されます。" : "当てはまるドメインはありません。");
	return html(R"(<div class="bar"><form class="toolbar" method="get" action="{}" data-auto data-part="domain-list"><input type="search" name="q" value="{}" placeholder="ドメイン・サイト名・概要で検索" aria-label="検索"></form>
<form class="toolbar" method="post" action="{}" data-part="domain-list"><input type="text" name="url" placeholder="URL かホスト名" aria-label="追加する URL かホスト名" required><button data-while="登録中…">+ 追加</button></form>{}</div>
<div id="domain-list">{}<div id="domain-cards" class="cards">{}</div>{}</div>)",
		Link(kPath), search, Link(std::string(kPath) + "/add"),
		action_button({ .action = std::string(kPath) + "/classify-visited", .label = "🔄 まだ無いものを全部分類", .question = "アクセス記録に出てきたドメインのうち、まだ辞書に無いものを分類キューに積みます。実行しますか？", .part = "domain-list" }),
		nothing, cards, more_bar({ .list = "domain-cards", .next = place_address(search, "", slice.end), .shown = slice.end, .total = slice.total }));
}

Html detail_view(const Visit& visit, const Json& found, const std::string& opened) {
	if (opened.empty()) return {};
	const std::optional<Json> domain = visit.find("/api/domains/" + path_part(opened));
	if (!domain) return {};
	const std::string& name = domain->at("domain").as_string();
	const std::string base = std::string(kPath) + "/" + path_part(name);
	Json row;
	for (const Json& item : found.at("items").items()) {
		if (item.at("domain").as_string() == name) row = item;
	}
	const std::string question = "「" + name + "」をドメイン辞書から削除しますか？";
	return detail_panel(name, place_address(visit.query("q"), ""), html(R"(<p>{}</p>{}{}{}<div class="actions">{}{}</div>)", outside_link("https://" + name + "/", "サイトを開く ↗"), stats_part(visit, *domain, row), private_part(*domain, base), edit_form(*domain, base, name),
		action_button({ .action = base + "/classify", .label = "再分類", .part = "domain-stats domain-" + name + "?" }),
		action_button({ .action = base + "/delete", .label = "削除", .style = "danger", .question = question, .part = "domain-list detail" })));
}

}
