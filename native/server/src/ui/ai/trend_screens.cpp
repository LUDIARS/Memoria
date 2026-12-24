// Domain: web-frontend
//トレンドの集積は Tendentia (別のサービス) が持つので、ここではジャンルごとの注目だけを見せる
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/ai/screens.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/ai/trends";

Html reason_badge(std::string_view reason) {
	if (reason == "cross") return badge("複数サイト");
	if (reason == "new") return badge("新登場", "good");
	return reason == "up" ? badge("急上昇", "busy") : badge(reason, "plain");
}

Html highlight(const Json& item) {
	Html reasons;
	for (const Json& reason : item.at("reasons").items()) reasons += reason_badge(reason.as_string());
	return html(R"(<li>{} {} <span class="muted">{} {}位</span></li>)", reasons, outside_link(item.at("url").as_string(), item.at("title").as_string()), item.at("sourceName").as_string(), plain(item.at("rank")));
}

std::string joined(const Json& names) {
	std::string out;
	for (const Json& name : names.items()) out += (out.empty() ? "" : " · ") + name.as_string();
	return out;
}

Html crossing(const Json& hits) {
	Html rows;
	for (const Json& hit : hits.items()) rows += html(R"(<li>{} <span class="muted">{}</span></li>)", hit.at("title").as_string(), joined(hit.at("sourceNames")));
	return rows.empty() ? rows : html(R"(<section class="panel"><h3>複数のサイトで話題</h3><ul class="plain-list">{}</ul></section>)", rows);
}

Html summary_view(const Json& summary) {
	Html genres;
	for (const Json& genre : summary.at("genres").items()) {
		Html rows;
		for (const Json& item : genre.at("highlights").items()) rows += highlight(item);
		genres += html(R"(<section class="card"><h3>{}</h3><ul class="plain-list">{}</ul></section>)", genre.at("label").as_string(), rows);
	}
	const Html nothing = genres.empty() ? empty_note("今は注目 (新登場・急上昇・複数のサイト) がありません。") : Html();
	return html(R"(<p class="muted">最終巡回 {}</p>{}{}<div class="cards">{}</div>)", date_time(summary.at("lastCrawledAt")), crossing(summary.at("crossHits")), nothing, genres);
}

Reply show_with(const Visit& visit, const Html& result) {
	return visit.show({
		.tab = "ai", .sub = "trends",
		.body = html(R"(<p class="muted">トレンドの集積は Tendentia が行っています。ここではジャンルごとの注目だけを出します。</p>{})", result), .styles = { "ai.css" },
	});
}

Reply show(Visit& visit) {
	return show_with(visit, html(R"(<div id="trend-summary" data-load="{}/summary"><p class="pulse muted">Tendentia から読み込み中…</p></div>)", kPath));
}

Reply show_summary(Visit& visit) {
	const Json answer = visit.get("/api/tendentia/summary");
	const std::optional<Link> open_url = web_link(answer.at("openUrl").as_string());
	const Html link = open_url ? html(R"(<p><a class="button ghost" href="{}" target="_blank" rel="noopener noreferrer">Tendentia で開く ↗</a></p>)", *open_url) : Html();
	return show_with(visit, html(R"(<div id="trend-summary">{}{}</div>)", link, answer.at("available").as_bool() ? summary_view(answer.at("summary")) : empty_note(answer.at("reason").as_string())));
}

}

void add_trend_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.show(std::string(kPath) + "/summary", show_summary);
}

}
