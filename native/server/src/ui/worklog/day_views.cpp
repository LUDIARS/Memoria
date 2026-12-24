// Domain: web-frontend
#include "ui/worklog/day_views.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>
#include <portus/util.hpp>

#include "js/date_parse.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"
#include "ui/record_address.hpp"
#include "ui/worklog/log_page.hpp"
#include "ui/worklog/sampling_note.hpp"

namespace memoria::server::ui::worklog_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr double kMsPerMinute = 60'000;
constexpr double kMsPerSecond = 1000;

struct EventLabel {
	std::string_view text;
	std::string_view style;
};

EventLabel label_of(std::string_view type) {
	if (type == "start") return { "🟢 起動", "good" };
	if (type == "stop") return { "🛑 停止", "plain" };
	if (type == "downtime") return { "⚠ 5 分を超えて停止", "bad" };
	if (type == "restart") return { "🔁 5 分以内に再起動", "busy" };
	return { type, "plain" };
}

std::string running_time(const Json& started_at) {
	const std::optional<std::int64_t> at = js::parse_date(started_at.as_string());
	return at ? " (" + minutes(static_cast<double>(portus::now_ms() - *at) / kMsPerMinute) + ")" : "";
}

Html running_panel(const Json& heartbeat) {
	if (heartbeat.is_null()) return html(R"(<p class="panel muted">サーバが動いている記録がまだありません。</p>)");
	const Json& started = heartbeat.at("server_started_at");
	return html(R"(<p class="panel log-running"><b>稼働中</b> 起動 {}{} <span class="muted">最後の記録 {}</span></p>)", date_time(started), running_time(started), clock(heartbeat.at("last_heartbeat_at")));
}

Html event_row(const Json& event) {
	const EventLabel label = label_of(event.at("type").as_string());
	const Json& ended = event.at("ended_at");
	const double lasted_ms = event.at("duration_ms").as_number();
	const Json& details = event.at("details");
	return html(R"(<li>{} {}{} <span class="muted">{}</span>{}</li>)", badge(label.text, label.style), date_time(event.at("occurred_at")), ended.is_null() ? std::string() : " → " + date_time(ended),
		lasted_ms > 0 ? grouped(lasted_ms / kMsPerSecond) + " 秒" : std::string(), details.is_null() ? Html() : html(R"(<div><code>{}</code></div>)", details.dump()));
}

using Counts = std::vector<std::pair<std::string, int>>;

std::string count_text(const Json& events) {
	Counts counts;
	for (const Json& event : events.items()) {
		const std::string& type = event.at("type").as_string();
		const auto found = std::ranges::find(counts, type, &std::pair<std::string, int>::first);
		if (found == counts.end()) counts.emplace_back(type, 1);
		else found->second += 1;
	}
	std::string out = std::to_string(events.items().size()) + " 件";
	for (const auto& [type, count] : counts) out += " / " + std::string(label_of(type).text) + " " + std::to_string(count);
	return out;
}

std::string_view dig_status(std::string_view status) {
	if (status == "pending") return "調査中";
	return status == "error" ? "失敗" : status == "done" ? "" : status;
}

Html dig_row(const Json& dig) {
	const std::string_view status = dig_status(dig.at("status").as_string());
	const std::string& summary = dig.at("summary").as_string();
	const double sources = dig.at("source_count").as_number();
	return html(R"(<li><span class="time">{}</span> <a href="{}">{}</a> {} <span class="muted">{}</span>{}</li>)", clock(dig.at("created_at")), Link(record_address("dig", plain(dig.at("id")))), dig.at("query").as_string(),
		status.empty() ? Html() : badge(status, status == "失敗" ? "bad" : "busy"), sources > 0 ? "情報源 " + grouped(sources) + " 件" : std::string(), summary.empty() ? Html() : html(R"(<p class="log-text">{}</p>)", summary));
}

Html game_row(const Json& game) {
	const bool is_steam = game.at("source") == Json("steam");
	const Json& played = game.at("duration_min");
	return html(R"(<li>{} <b>{}</b> <span class="muted">{}{}</span><div class="muted">{}</div></li>)", badge(is_steam ? "Steam" : "アプリ", is_steam ? "" : "good"), game.at("title").as_string(),
		played.is_number() ? plain(played) + " 分 · " : std::string(), clock(game.at("occurred_at")), game.at("detail").as_string());
}

}

Reply show_server_events(Visit& visit) {
	const std::string date = asked_date(visit);
	const Json events = visit.get(address("/api/worklog/server-events", { { "date", date } })).at("items");
	Html rows;
	for (const Json& event : events.items()) rows += event_row(event);
	const Html list = rows.empty() ? empty_note("この日の記録はありません。") : html(R"(<ul class="rows">{}</ul>)", rows);
	return show_day(visit, { "schedule", date, rows.empty() ? "サーバの起動や停止はありません" : count_text(events), html(R"({}{})", running_panel(visit.get("/api/uptime").at("heartbeat")), list) });
}

Reply show_digs(Visit& visit) {
	constexpr std::size_t kPageSize = 200;
	const std::string date = asked_date(visit);
	const std::size_t offset = offset_of(visit.query("offset"));
	const Json page = visit.get(address("/api/diary/" + path_part(date) + "/digs", { { "limit", std::to_string(kPageSize) }, { "offset", std::to_string(offset) } }));
	const std::size_t shown = offset + page.at("items").items().size();
	const Json& written_total = page.at("total");
	const std::size_t total = written_total.is_number() ? static_cast<std::size_t>(written_total.as_number()) : shown;
	Html rows;
	for (const Json& dig : page.at("items").items()) rows += dig_row(dig);
	const std::string next = address(path_of("dig"), { { "date", date }, { "offset", std::to_string(shown) } });
	const Html list = total == 0 ? empty_note("この日のディグはありません。") : html(R"(<ul id="log-digs" class="rows">{}</ul>{})", rows, more_bar({ .list = "log-digs", .next = next, .shown = shown, .total = total }));
	return show_day(visit, { "dig", date, "ディグ " + std::to_string(total) + " 件", list });
}

Reply show_games(Visit& visit) {
	const std::string date = asked_date(visit);
	const Json settings = visit.get("/api/activity/settings");
	const Json games = visit.get(address("/api/activity/games", { { "date", date } })).at("items");
	Html rows;
	double played = 0;
	for (const Json& game : games.items()) {
		rows += game_row(game);
		played += game.at("duration_min").as_number();
	}
	const std::string summary = std::to_string(games.items().size()) + " 件" + (played > 0 ? " · 合計 " + minutes(played) : "");
	const Html list = rows.empty() ? empty_note("この日のゲームの記録はありません。") : html(R"(<ul class="rows">{}</ul>)", rows);
	return show_day(visit, { "games", date, summary, html(R"({}{})", sampling_note(settings), list) });
}

}
