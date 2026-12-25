// Domain: web-frontend
#include "ui/llm_usage/screens.hpp"

#include <string>
#include <string_view>
#include <utility>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/llm_usage/history_view.hpp"
#include "ui/llm_usage/llm_place.hpp"
#include "ui/llm_usage/remaining_view.hpp"
#include "ui/llm_usage/sessions_view.hpp"
#include "ui/llm_usage/totals_view.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using namespace llm_screen;
using portus::Json;
using portus::Reply;

namespace {

Reply show_page(const Visit& visit, Html body) {
	return visit.show({ .tab = "llm", .body = std::move(body), .styles = { "llm-usage.css" } });
}

Html reading_state(const Json& dashboard) {
	const Json& sync = dashboard.at("sync");
	const std::string& state = sync.at("state").as_string();
	if (state == "running") return html(R"(<p class="pulse">記録を読んでいます… {} / {}</p>)", plain(sync.at("progress").at("current")), plain(sync.at("progress").at("total")));
	if (state == "failed") return html(R"(<p class="failure">記録を読めませんでした: {}</p>)", plain(sync.at("error")));
	const Json& sources = dashboard.at("sources");
	const double failed = sources.at("failed").as_number();
	return html(R"(<p class="muted">最後に読んだ時刻 {} · 記録のファイル {} 個{}</p>)", date_time(sources.at("last_imported_at")), grouped(sources.at("total").as_number()), failed > 0 ? " (読めなかったもの " + grouped(failed) + " 個)" : std::string());
}

Html footnote(const Json& dashboard) {
	const Json& method = dashboard.at("methodology");
	const Json& old = dashboard.at("legacy");
	const double old_rows = old.at("records").as_number();
	return html(R"(<p class="muted">費用は公式の API の定価 ({} の料金表) に直した目安で、請求された額でも、契約の枠の減りでもありません。料金の分からないモデルは足していません。長さの分からないキャッシュへの書き込みは、5 分の単価 (いちばん安いほう) で計算しています。はじめは {} 日前までの記録を読み、そのあとは Memoria にためていきます。{}</p>)",
		plain(method.at("price_version")), plain(method.at("initial_import_days")), old_rows > 0 ? "前の形の集計 " + grouped(old_rows) + " 行は、応答ごとに計算し直せないので入れていません。" : std::string());
}

Reply show(Visit& visit) {
	const LlmPlace place = LlmPlace::read(visit);
	const Json dashboard = visit.get(address("/api/llm-usage", { { "from", place.from }, { "to", place.to } }));
	const bool is_reading = dashboard.at("sync").at("state") == Json("running");
	const Json& period = dashboard.at("period");
	const Html refresh = is_reading ? Html() : action_button({ .action = std::string(kPath) + "/sync", .label = "ログを更新", .style = "", .part = "llm-head llm-numbers" });
	const Following reading = follow(visit, is_reading, "llm-usage-sync", "now", "2");
	const Html head = html(R"(<section id="llm-head" class="panel" data-refresh="{}" data-chain="{}"><div class="toolbar"><h2>🧠 LLM の使用量</h2><span class="grow"></span>{}</div>{}</section>)", reading.seconds, reading.chains, refresh, reading_state(dashboard));
	const Html numbers = html(R"(<div id="llm-numbers" data-refresh="{}" data-chain="{}">{}{}{}<div class="halves">{}{}</div>{}{}{}{}</div>)", reading.seconds, reading.chains, today_panel(dashboard), period_panel(period, place), projects_panel(period.at("by_project")),
		weekly_panel(dashboard.at("weekly")), daily_panel(dashboard.at("daily")), sessions_panel(dashboard, place, offset_of(visit.query("offset"))), total_panel(dashboard), inventory_panel(dashboard.at("inventory")), footnote(dashboard));
	return show_page(visit, html(R"({}{}{})", head, remaining_to_load(place), numbers));
}

Reply show_remaining(Visit& visit) {
	return show_page(visit, remaining_part(visit, LlmPlace::read(visit)));
}

Reply start_reading(Visit& visit) {
	visit.send("POST", "/api/llm-usage/sync");
	return visit.back(kPath);
}

}

void add_llm_usage_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.show(kRemainingPath, show_remaining);
	screens.act(std::string(kPath) + "/sync", start_reading);
}

}
