// Domain: web-frontend
#include "ui/worklog/app_usage_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/chart.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/worklog/log_page.hpp"
#include "ui/worklog/sampling_note.hpp"

namespace memoria::server::ui::worklog_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr double kSecondsPerMinute = 60;
constexpr double kMinutesPerHour = 60;
constexpr int kBadGateway = 502;

std::string kind_label(const std::string& kind) {
	constexpr std::array kLabels = std::to_array<std::pair<std::string_view, std::string_view>>({
		{ "work", "💼 仕事" }, { "game", "🎮 ゲーム" }, { "browser", "🌐 ブラウザ" }, { "messaging", "💬 メッセージ" }, { "media", "🎬 メディア" }, { "creative", "🎨 クリエイティブ" }, { "other", "❓ その他" },
	});
	for (const auto& [name, label] : kLabels) {
		if (name == kind) return std::string(label);
	}
	return kind;
}

Bar minutes_bar(std::string label, const Json& row, const std::string& more = "") {
	const double spent = std::round(row.at("total_sec").as_number() / kSecondsPerMinute);
	return { .label = std::move(label), .value = spent, .text = plain(spent) + " 分" + more };
}

Html apps_panel(const Visit& visit, const Json& settings, const std::string& date) {
	if (!settings.at("app_sampling").as_bool()) return html(R"(<section class="panel"><h3>💻 アプリを使った時間</h3>{}</section>)", empty_note("記録は切ってあります。"));
	const Json apps = visit.get(address("/api/activity/apps", { { "date", date } })).at("items");
	std::vector<Bar> bars;
	double samples = 0;
	for (const Json& app : apps.items()) {
		bars.push_back(minutes_bar(app.at("process_name").as_string(), app, " / " + plain(app.at("samples")) + " 回"));
		samples += app.at("samples").as_number();
	}
	return html(R"(<section class="panel"><h3>💻 アプリを使った時間</h3><p class="muted">{} 秒ごとに、前に出ているアプリを {} 回記録しました。</p>{}</section>)", plain(settings.at("app_sample_sec")), plain(samples),
		bars.empty() ? empty_note("この日の記録はまだありません。") : bar_list(bars));
}

Html work_panel(const Visit& visit, const Json& settings, const std::string& date) {
	if (!settings.at("app_sampling").as_bool()) return {};
	const Json spent = visit.get(address("/api/activity/work-time", { { "date", date } }));
	std::vector<Bar> bars;
	for (const Json& kind : spent.at("by_kind").items()) bars.push_back(minutes_bar(kind_label(plain(kind.at("kind"))), kind));
	std::ranges::stable_sort(bars, std::ranges::greater{}, &Bar::value);
	return html(R"(<section class="panel"><h3>💼 仕事の時間: {}</h3>{}<p class="muted">「データベース → アプリ」で分類してあるアプリだけを数えています。</p></section>)", minutes(spent.at("work_total_min").as_number()), bar_list(bars));
}

Html steam_row(const Json& game) {
	const double recent = game.at("playtime_2weeks_min").as_number();
	const double all = game.at("playtime_forever_min").as_number();
	const std::string recent_text = recent > 0 ? "2 週間で " + minutes(recent) : "";
	const std::string all_text = all > 0 ? "通算 " + plain(std::round(all / kMinutesPerHour)) + " 時間" : "";
	return html(R"(<li><b>{}</b> <span class="muted">{}{}{}</span></li>)", game.at("name").as_string(), recent_text, recent > 0 && all > 0 ? " / " : "", all_text);
}

Html steam_panel(const Visit& visit, const Json& settings) {
	constexpr std::size_t kMostGames = 30;
	Html list = empty_note("記録は切ってあります。");
	Html source;
	if (settings.at("steam_enabled").as_bool()) {
		source = html(R"(<p class="muted">{}から取っています。</p>)", settings.at("steam_api_key_set").as_bool() ? "Steam の Web API " : "この PC の Steam のファイル");
		Html rows;
		std::size_t shown = 0;
		const Json games = visit.get("/api/activity/steam/recent").at("items");
		for (const Json& game : games.items()) {
			if (shown++ < kMostGames) rows += steam_row(game);
		}
		list = rows.empty() ? empty_note("まだ記録がありません。1 時間以内に入ります。「いますぐ取得」を押すと、すぐに取ります。") : html(R"(<ul class="rows">{}</ul>)", rows);
	}
	const std::string base = path_of("activity") + "/steam";
	return html(R"(<section class="panel"><h3>🎮 Steam で最近遊んだゲーム</h3>{}{}<div class="actions">{}{}</div><p class="muted">「名前を解決」は、この PC に入っていないゲームの名前を Steam のストアで調べます。</p></section>)", source, list,
		action_button({ .action = base + "/sample", .label = "🔄 いますぐ取得", .waiting = "取得中…" }), action_button({ .action = base + "/names", .label = "🏷️ 名前を解決", .waiting = "調べています…" }));
}

}

Html sampling_note(const Json& settings) {
	if (settings.at("app_sampling").as_bool() || settings.at("steam_enabled").as_bool()) return {};
	return html(R"(<p class="panel">アプリと Steam の記録は、はじめは切ってあります。<a href="/ui/settings/ai">設定 → AI / モデル</a> の「AI 自動処理」にある「PC アプリ使用統計」と「Steam プレイ統計」で入れられます。</p>)");
}

Reply show_app_usage(Visit& visit) {
	const std::string date = asked_date(visit);
	const Json settings = visit.get("/api/activity/settings");
	return show_day(visit, { "activity", date, "", html(R"({}<div class="halves"><div>{}{}</div>{}</div>)", sampling_note(settings), work_panel(visit, settings, date), apps_panel(visit, settings, date), steam_panel(visit, settings)) });
}

Reply sample_steam(Visit& visit) {
	const Json taken = visit.send("POST", "/api/activity/steam/sample-now");
	if (const Json& error = taken.at("error"); !error.is_null()) throw Refused(kBadGateway, "Steam から取得できませんでした: " + plain(error));
	return visit.back(path_of("activity"), "Steam (" + plain(taken.at("source")) + ") から " + plain(taken.at("count")) + " 件を取得しました");
}

Reply resolve_steam_names(Visit& visit) {
	const Json done = visit.send("POST", "/api/activity/steam/resolve-now");
	return visit.back(path_of("activity"), "名前が分かったもの " + plain(done.at("resolved")) + " 件 / 見つからなかったもの " + plain(done.at("notFound")) + " 件 / 調べられなかったもの " + plain(done.at("errors")) + " 件");
}

}
