// Domain: web-frontend
#include "ui/diary/week_view.hpp"

#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/diary/day_work_view.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

constexpr std::string_view kWritingParts = "diary-weeks diary-week";

Html written_text(const Json& report, const WritingState& state) {
	if (state.is_writing) return html(R"(<p class="pulse muted">週報を書いています…</p>)");
	if (state.status == "absent") return empty_note("この週の週報はまだ作成されていません。「作成」を押すと生成できます。");
	const std::string& error = report.at("error").as_string();
	if (state.status == "error") return html(R"(<p class="failure">エラー: {}</p>)", error.empty() ? std::string("不明") : error);
	return html(R"(<p class="written">{}</p>)", report.at("summary").as_string());
}

}

Html week_view(const Visit& visit, const DiaryPlace& place, const WritingQueue& queue) {
	const Json report = visit.get("/api/weekly/" + path_part(place.week));
	const std::string& start = report.at("week_start").as_string();
	const WritingState state = WritingState::of(queue.weeks, report, start);
	const std::string base = std::string(kPath) + "/weeks/" + path_part(place.week);
	const Html remove = action_button({ .action = base + "/delete", .label = "削除", .style = "danger", .question = start + " の週報を削除しますか？", .part = "diary-weeks diary-opened" });
	return html(R"(<div id="diary-week" data-refresh="{}" data-chain="{}" data-from="{}"><section class="panel"><h2>{} 〜 {}</h2><div class="toolbar">{}<span class="grow"></span>{}{}</div>{}</section>
<section class="panel"><h3>GitHub のコミット (リポごと)</h3>{}</section></div>)",
		state.writing.seconds, state.writing.chains, place.address(kProgressPath), calendar_day(start), calendar_day(report.at("week_end").as_string()), state.badge(), state.make_button(base + "/generate", kWritingParts), remove, written_text(report, state),
		commit_rows(report.at("github_summary").at("repos")));
}

}
