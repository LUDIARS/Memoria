// Domain: web-frontend
#include "ui/goals/own_goals_view.hpp"

#include <cstddef>
#include <map>
#include <string_view>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/api.hpp"
#include "ui/format.hpp"
#include "ui/goals/roadmap_view.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::goal_screen {

using portus::Json;

namespace {

constexpr std::size_t kDateLength = 10;		//2026-03-07

std::string_view label_of(std::string_view status) {
	if (status == "done") return "達成";
	return status == "doing" ? "進行中" : "未着手";
}

Html status_badge(std::string_view status) {
	if (status == "done") return badge("✅ 達成", "good");
	return status == "doing" ? badge("🔄 進行中", "busy") : badge("📋 未着手");
}

//日ごとの評価を、日の数字の丸で並べる
Html evaluation_dot(const Json& evaluation) {
	const std::string& date = evaluation.at("date").as_string();
	const std::string& status = evaluation.at("status").as_string();
	const std::string day = date.size() == kDateLength ? date.substr(kDateLength - 2) : date;
	return html(R"(<span class="dot {}" title="{} {}">{}</span>)", status, date, label_of(status), day.starts_with('0') ? day.substr(1) : day);
}

Html goal_card(const Json& goal, const Html& dots) {
	const std::string due = goal.at("due_at").as_string().substr(0, kDateLength);
	const std::string& details = goal.at("details").as_string();
	return html(R"(<li><div class="toolbar"><strong>{}</strong>{}{}</div>{}{}</li>)", goal.at("title").as_string(), status_badge(goal.at("status").as_string()), due.empty() ? Html() : html(R"(<span class="muted">期限: {}</span>)", due),
		details.empty() ? Html() : html(R"(<p class="details">{}</p>)", details), dots.empty() ? html(R"(<p class="muted">まだ評価の記録はありません (毎朝 7 時に自動で記録)</p>)") : html(R"(<div class="dots">{}</div>)", dots));
}

}

Html own_goals_view(const Visit& visit, const std::string& month) {
	try {
		const Json goals = visit.get("/api/tasks?kind=goal&limit=200").at("items");
		if (goals.items().empty()) return html(R"(<div id="own-goals"></div>)");
		std::map<std::string, Html> dots;		//目標の番号 → 評価の並び
		const Json evaluations = visit.get(address("/api/goal-evals", { { "month", month } }));
		for (const Json& evaluation : evaluations.items()) dots[plain(evaluation.at("goal_id"))] += evaluation_dot(evaluation);
		Html cards;
		for (const Json& goal : goals.items()) cards += goal_card(goal, dots[plain(goal.at("id"))]);
		return html(R"(<section id="own-goals"><h2>📌 個別の目標 <span class="muted">{} ・ {} 件</span></h2><ul class="rows">{}</ul></section>)", month_label(month), goals.items().size(), cards);
	} catch (const Refused& refused) {
		return html(R"(<section id="own-goals"><h2>📌 個別の目標</h2><p class="failure">読めません: {}</p></section>)", refused.what());
	}
}

}
