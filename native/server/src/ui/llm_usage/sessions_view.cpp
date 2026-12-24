// Domain: web-frontend
#include "ui/llm_usage/sessions_view.hpp"

#include <string>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/llm_usage/totals_view.hpp"
#include "ui/llm_usage/usage_text.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::llm_screen {

using portus::Json;

namespace {

//長い番号は、頭と終わりだけ
std::string short_id(const std::string& id) {
	constexpr std::size_t kLongest = 20;
	constexpr std::size_t kHead = 8;
	constexpr std::size_t kTail = 6;
	return id.size() > kLongest ? id.substr(0, kHead) + "…" + id.substr(id.size() - kTail) : id;
}

Html projects_of(const Json& projects) {
	Html out;
	for (const Json& project : projects.items()) out += html(R"(<small>{}: {}</small>)", project_name(project), project_cost(project));
	return out;
}

std::string model_text(const Json& session) {
	const std::string& models = session.at("models").as_string();
	const std::string& efforts = session.at("efforts").as_string();
	const double agents = session.at("subagents").as_number();
	return (models.empty() ? "モデル不明" : models) + (efforts.empty() || efforts == "unknown" ? "" : " / " + efforts) + (agents > 0 ? " / 子エージェント " + grouped(agents) : "");
}

Html session_row(const Json& session) {
	const std::string& id = session.at("session_id").as_string();
	return html(R"(<tr><th scope="row"><code title="{}">{}</code>{}</th><td class="words-cell">{}<small>{}</small></td><td class="words-cell">{}<small>{}</small></td><td><b>{}</b>{}</td><td>{}</td><td>{}</td><td>{}</td></tr>)",
		id, short_id(id), projects_of(session.at("projects")), session.at("provider").as_string(), model_text(session), date_time(session.at("started_at")), date_time(session.at("ended_at")), usd(session.at("cost_usd").as_number()),
		session.at("unpriced_responses").as_number() > 0 ? html(R"(<small>一部は料金不明</small>)") : Html(), compact(session.at("total_tokens").as_number()), percent(session.at("cache_hit_rate")), grouped(session.at("contexts").as_number()));
}

}

Html sessions_panel(const Json& dashboard, const LlmPlace& place, std::size_t offset) {
	constexpr std::size_t kPageSize = 50;
	const Json& period = dashboard.at("period");
	const Slice slice = slice_of(dashboard.at("sessions"), offset, kPageSize);
	if (slice.total == 0) return html(R"(<section class="panel"><h3>会話ごと</h3>{}</section>)", empty_note("この期間の記録はありません。"));
	Html rows;
	for (const Json& session : slice.items) rows += session_row(session);
	const Html cut = period.at("sessions_truncated").as_bool() ? html(R"(<p class="muted">新しい {} 件までを出しています。{} 件の全部が、上の集計に入っています。</p>)", slice.total, grouped(period.at("sessions_total").as_number())) : Html();
	return html(R"(<section class="panel"><h3>会話ごと <span class="muted">{} 〜 {}</span></h3>{}<div class="wide-table"><table class="numbers"><thead><tr><th>会話</th><th class="words-cell">モデル</th><th class="words-cell">はじめと終わり</th><th>費用の目安</th><th>トークン</th><th>キャッシュ</th><th>応答</th></tr></thead><tbody id="llm-sessions">{}</tbody></table></div>{}</section>)",
		period.at("from").as_string(), period.at("to").as_string(), cut, rows, more_bar({ .list = "llm-sessions", .next = with_query(place.address(), "offset", std::to_string(slice.end)), .shown = slice.end, .total = slice.total }));
}

}
