// Domain: web-frontend
#include "ui/clever_search/report_view.hpp"

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

#include "ui/address.hpp"
#include "ui/chart.hpp"
#include "ui/format.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"
#include "ui/record_address.hpp"

namespace memoria::server::ui::clever_search_screen {

using portus::Json;

namespace {

constexpr std::size_t kPageSize = 100;

constexpr std::array kSourceNames = std::to_array<std::pair<std::string_view, std::string_view>>({
	{ "activity", "活動" }, { "external_chat", "会話" }, { "bookmark", "ブックマーク" }, { "dig", "Dig" }, { "dictionary", "辞書" }, { "note", "ノート" },
	{ "diary", "日記" }, { "weekly_report", "週報" }, { "task", "タスク" }, { "implementation_note", "改善記録" },
});

std::string when(const Json& at) {
	return at.as_string().empty() ? "日時不明" : date_time(at);
}

Html citation(const Json& item) {
	const std::string& type = item.at("sourceType").as_string();
	const std::string id = plain(item.at("sourceId"));
	const std::string subtype = plain(item.at("sourceSubtype"));
	const std::string screen = record_address(type, id);
	const std::string& title = item.at("title").as_string();
	return html(R"(<li><div class="from"><span>{} #{}{}</span><time>{}</time></div><b>{}</b><blockquote>{}</blockquote></li>)",
		source_name(type), id, subtype.empty() ? "" : " · " + subtype, when(item.at("occurredAt")), screen.empty() ? html(R"({})", title) : html(R"(<a href="{}">{}</a>)", Link(screen), title), item.at("excerpt").as_string());
}

Html citations(const std::vector<Json>& items) {
	Html out;
	for (const Json& item : items) out += citation(item);
	return out;
}

std::string all_address(const std::string& report, const std::string& category, std::size_t offset = 0) {
	return address(kPath, { { "report", report }, { "all", category }, { "offset", offset > 0 ? std::to_string(offset) : "" } });
}

//全部の引用。何千件にもなるので、押すまで出さず、出すときも少しずつ
Html all_citations(const Visit& visit, const std::string& report, const Json& category) {
	const std::string& key = category.at("key").as_string();
	const std::string part = "all-" + key;
	const std::size_t total = category.at("citations").items().size();
	if (visit.query("all") != key) {
		return html(R"(<div id="{}"><a class="button ghost small" href="{}" data-part="{}">全引用 {} 件を展開</a></div>)", part, Link(all_address(report, key)), part, total);
	}
	const Slice slice = slice_of(category.at("citations"), offset_of(visit.query("offset")), kPageSize);
	const std::string list = "citations-" + key;
	return html(R"(<div id="{}"><h4>全引用 <a class="button ghost small" href="{}" data-part="{}">たたむ</a></h4><ul id="{}" class="citations">{}</ul>{}</div>)",
		part, Link(all_address(report, "")), part, list, citations(slice.items), more_bar({ .list = list, .next = all_address(report, key, slice.end), .shown = slice.end, .total = slice.total }));
}

Html category_view(const Visit& visit, const std::string& report, const Json& category) {
	std::string breakdown;
	for (const Json& item : category.at("sourceBreakdown").items()) {
		breakdown += (breakdown.empty() ? "" : " / ") + source_name(item.at("sourceType").as_string()) + " " + plain(item.at("count"));
	}
	return html(R"(<article class="panel"><h3>{} {}</h3><p>{}</p><p class="muted">{}</p><h4>代表の引用</h4><ul class="citations">{}</ul>{}</article>)",
		category.at("label").as_string(), badge(grouped(category.at("count").as_number()) + " 件"), category.at("summary").as_string(), breakdown, citations(category.at("representatives").items()), all_citations(visit, report, category));
}

Html timeline(const Json& months) {
	std::vector<Bar> bars;
	for (const Json& item : months.items()) bars.push_back({ item.at("month").as_string(), item.at("count").as_number(), grouped(item.at("count").as_number()) + " 件" });
	return bars.empty() ? Html() : html(R"(<details><summary>月ごとの件数</summary>{}</details>)", bar_list(bars));
}

}

std::string source_name(const std::string& type) {
	for (const auto& [name, label] : kSourceNames) {
		if (name == type) return std::string(label);
	}
	return type;
}

Html report_view(const Visit& visit, const Json& answer) {
	const Json& report = answer.at("report");
	const std::string id = plain(answer.at("reportId"));
	const std::string period = report.at("firstOccurredAt").as_string().empty() ? "なし" : when(report.at("firstOccurredAt")) + " 〜 " + when(report.at("lastOccurredAt"));
	Html categories;
	if (!report.at("unavailable").items().empty()) categories += html(R"(<p class="notice">Actio に届かなかったので、タスクは入っていません。もう一度探すと作り直します。</p>)");
	for (const Json& category : report.at("categories").items()) categories += category_view(visit, id, category);
	return html(R"(<section class="panel"><h2>「{}」 <span class="muted">報告 #{}</span></h2><p>{}</p><dl class="facts"><dt>一致</dt><dd>{} 件</dd><dt>記録の期間</dt><dd>{}</dd><dt>検索</dt><dd>{} ms</dd></dl>{}</section>{})",
		report.at("query").as_string(), id, report.at("summary").as_string(), grouped(report.at("totalHits").as_number()), period, plain(report.at("searchElapsedMs")), timeline(report.at("timeline")),
		categories.empty() ? empty_note("一致する記録はありませんでした。") : categories);
}

}
