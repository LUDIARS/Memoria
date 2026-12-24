// Domain: web-frontend
#include "ui/llm_usage/remaining_view.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>
#include <portus/util.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/llm_usage/remaining_chart.hpp"
#include "ui/llm_usage/usage_text.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::llm_screen {

using portus::Json;

namespace {

constexpr std::array kSpans = std::to_array<Choice>({ { "3m", "3 ヶ月 (90 日)" }, { "1m", "1 ヶ月 (30 日)" }, { "1w", "1 週間" }, { "1d", "1 日" }, { "1h", "1 時間" } });
constexpr std::string_view kDefaultSpan = "1w";
constexpr std::string_view kPart = "llm-remaining";

Html section(const Html& body) {
	return html(R"(<section id="llm-remaining" class="panel"><h3>契約の残り</h3>{}</section>)", body);
}

Html moving_link(const LlmPlace& place, std::string_view label) {
	return html(R"(<a class="button ghost" href="{}" data-part="{}">{}</a>)", Link(place.address()), kPart, label);
}

Html controls(const LlmPlace& place) {
	return html(R"(<form class="toolbar" method="get" action="{}" data-auto data-part="{}">{}{}<label>長さ <select name="span">{}</select></label>
<label>はじめ (日本時間) <input type="datetime-local" name="start" value="{}" max="{}"></label>{}</form>)",
		Link(kPath), kPart, place.from.empty() ? Html() : hidden_field("from", place.from), place.to.empty() ? Html() : hidden_field("to", place.to),
		choices(kSpans, place.span.empty() ? kDefaultSpan : std::string_view(place.span)), place.start, jst_input(portus::now_ms() / 1000), moving_link(place.with_start(""), "直近を見る"));
}

struct Shown {
	ChartRange range;
	std::int64_t now = 0;
};

//見ている長さだけ、前と次へ
Html neighbors(const LlmPlace& place, const Shown& shown) {
	const std::int64_t length = shown.range.to - shown.range.from;
	const Html before = shown.range.from > 0 ? moving_link(place.with_start(jst_input(std::max<std::int64_t>(0, shown.range.from - length))), "← 前") : Html();
	const Html after = shown.range.to < shown.now ? moving_link(place.with_start(jst_input(shown.range.to)), "次 →") : Html();
	return html(R"(<div class="toolbar">{}<span class="muted">{} {} 〜 {} {}</span>{}</div>)", before, jst_day(shown.range.from), jst_clock(shown.range.from), jst_day(shown.range.to), jst_clock(shown.range.to), after);
}

Html provider_charts(const Json& found, const std::string& provider, const std::string& name, const ChartRange& range) {
	std::vector<Json> points;
	for (const Json& point : found.at("points").items()) {
		if (point.at("provider") == Json(provider)) points.push_back(point);
	}
	std::ranges::stable_sort(points, {}, [](const Json& point) { return point.at("ts").as_number(); });
	const std::string plan = points.empty() ? "" : plain(points.back().at("plan"));
	return html(R"(<div><h4>{}{}</h4>{}{}</div>)", name, plan.empty() ? std::string() : " (" + plan + ")", remaining_chart(points, "週の枠", "usedWeeklyPct", "resetWeeklyAt", range),
		remaining_chart(points, "短い枠 (日ごと / 5 時間)", "used5hPct", "reset5hAt", range));
}

Html charts(const Visit& visit, const LlmPlace& place) {
	std::string from;
	if (!place.start.empty()) {
		const std::optional<std::int64_t> start = read_jst_input(place.start);
		if (!start || *start < 0) return html(R"(<p class="failure">はじめの日時を読めません。選び直してください。</p>)");
		from = std::to_string(*start);
	}
	const Json found = visit.get(address("/api/llm-usage/remaining", { { "range", place.span.empty() ? kDefaultSpan : std::string_view(place.span) }, { "from", from } }));
	const auto seconds = [&](const char* key) { return static_cast<std::int64_t>(found.at(key).as_number()); };
	const Shown shown{ .range = { seconds("from"), seconds("to") }, .now = seconds("now") };
	return html(R"({}<div class="halves">{}{}</div><p class="muted">100% がまだ使っていない状態、0% が上限です。線が無い所は、記録がありません。</p>)", neighbors(place, shown),
		provider_charts(found, "claude-code", "Claude", shown.range), provider_charts(found, "codex-cli", "Codex", shown.range));
}

}

Html remaining_to_load(const LlmPlace& place) {
	return html(R"(<section id="llm-remaining" class="panel" data-load="{}"><h3>契約の残り</h3><p class="muted">Concordia の記録を読んでいます…</p></section>)", place.address(kRemainingPath));
}

Html remaining_part(const Visit& visit, const LlmPlace& place) {
	try {
		return section(html(R"({}{})", controls(place), charts(visit, place)));
	} catch (const Refused& refused) {
		return section(html(R"({}<p class="failure">契約の残りを出せません: {}</p>)", controls(place), refused.what()));
	}
}

}
