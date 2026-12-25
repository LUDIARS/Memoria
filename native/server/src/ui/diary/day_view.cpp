// Domain: web-frontend
#include "ui/diary/day_view.hpp"

#include <optional>
#include <string_view>

#include "ui/address.hpp"
#include "ui/diary/day_browsing_view.hpp"
#include "ui/diary/day_health_view.hpp"
#include "ui/diary/day_work_view.hpp"
#include "ui/format.hpp"
#include "ui/markdown.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

constexpr std::string_view kWritingParts = "diary-calendar diary-writing diary-improve";

std::string base_of(const std::string& date) {
	return std::string(kPath) + "/" + path_part(date);
}

//天気を取っていなかった日は、何も出さない
Html weather_tag(const Visit& visit, const std::string& date) {
	const std::optional<Json> snapshot = visit.find("/api/weather/snapshot/" + path_part(date));
	if (!snapshot || snapshot->at("summary").is_null()) return {};
	const Json& summary = snapshot->at("summary");
	std::string text = summary.at("icon").as_string() + " " + summary.at("label").as_string();
	if (summary.at("temp_max").is_number() && summary.at("temp_min").is_number()) text += " " + grouped(summary.at("temp_max").as_number()) + "/" + grouped(summary.at("temp_min").as_number()) + "℃";
	const double rain = summary.at("precipitation_sum").as_number();
	if (rain > 0) text += " ☔" + fixed(rain, 1) + "mm";
	return html(R"(<span class="weather">{}</span>)", text);
}

Html work_minutes(const Json& entry) {
	const Json& value = entry.at("work_minutes");
	return value.is_number() && value.as_number() >= 0 ? badge("推定作業 " + minutes(value.as_number())) : Html();
}

Html written_text(const Json& entry, const WritingState& state) {
	if (state.is_writing) return html(R"(<p class="pulse muted">作業内容とハイライトを書いています…</p>)");
	if (state.status == "absent") return empty_note("この日の日記はまだ作成されていません。「作成」を押すと生成できます。");
	if (state.status == "error") {
		const std::string& error = entry.at("error").as_string();
		return html(R"(<p class="failure">エラー: {}</p>)", error.empty() ? "不明" : error);
	}
	const auto text = [&](const char* key) { return entry.at(key).as_string().empty() ? std::string("(なし)") : entry.at(key).as_string(); };
	return html(R"(<h3>作業内容</h3><p class="written">{}</p><h3>ハイライト</h3><p class="written">{}</p>)", text("work_content"), text("highlights"));
}

Html writing_part(const DiaryPlace& place, const Json& entry, const WritingState& state) {
	const std::string base = base_of(place.day);
	return html(R"(<div id="diary-writing" data-refresh="{}" data-chain="{}" data-from="{}"><div class="toolbar">{}{}<span class="grow"></span>{}
<form class="inline" method="post" action="{}" data-part="notices"><button class="ghost" title="この日の作業ログから、🤖 AI タブの記事を生成します" data-while="生成中…">📝 AIノートを書く</button></form>{}</div>{}</div>)",
		state.writing.seconds, state.writing.chains, place.address(kProgressPath), state.badge(), work_minutes(entry), state.make_button(base + "/generate", kWritingParts), Link(base + "/ai-note"),
		action_button({ .action = base + "/delete", .label = "削除", .style = "danger", .question = place.day + " の日記を削除しますか？ (アクセスログ自体は消えません)", .part = "diary-calendar diary-opened" }), written_text(entry, state));
}

//ほかのサービスが書いた節。直すことはできず、消すだけ
Html outside_sections(const Visit& visit, const std::string& date) {
	Html out;
	const Json sections = visit.get("/api/diary/" + path_part(date) + "/sections");
	for (const Json& section : sections.at("items").items()) {
		const std::string& title = section.at("title").as_string();
		const std::string& source = section.at("source").as_string();
		out += html(R"(<section class="panel"><div class="toolbar"><h3>{}</h3><span class="muted">{} · {}</span><span class="grow"></span>{}</div>{}</section>)", title, source, date_time(section.at("updated_at")),
			action_button({ .action = base_of(date) + "/sections/" + path_part(source) + "/delete", .label = "削除", .style = "danger small", .question = "「" + title + "」 (" + source + ") を削除しますか？", .part = "diary-sections" }),
			markdown(section.at("markdown").as_string()));
	}
	return html(R"(<div id="diary-sections">{}</div>)", out);
}

Html notes_form(const Json& entry, const std::string& date) {
	return html(R"(<form class="foundation-form" method="post" action="{}" data-part="diary-calendar"><h3>メモ・補足</h3>
<textarea name="notes" rows="5" placeholder="補足や訂正を書くと、次の再生成で反映されます。" aria-label="メモ・補足">
{}</textarea><div class="actions"><button data-while="保存中…">メモを保存</button></div></form>)", Link(base_of(date) + "/notes"), entry.at("notes").as_string());
}

Html improve_form(const std::string& date) {
	return html(R"(<details id="diary-improve"><summary>🔧 この日記を直してもらう</summary><form class="foundation-form" method="post" action="{}" data-part="{}">
<p class="muted">直したいことを書いて押すと、その指示を足して、この日の分だけを作り直します (例: もっと簡潔に / ○○の話題を強調 / 時間帯を詳しく)。指示は残りません。</p>
<textarea name="improve" rows="3" placeholder="例: 12〜15時を2行に分けて、Memoria の作業を主役に書き直して" aria-label="直したいこと" required></textarea>
<div class="actions"><button data-while="投入中…">直して再生成</button></div></form></details>)", Link(base_of(date) + "/improve"), kWritingParts);
}

}

Html day_view(const Visit& visit, const DiaryPlace& place, const WritingQueue& queue) {
	const Json entry = visit.get("/api/diary/" + path_part(place.day));
	const WritingState state = WritingState::of(queue.days, entry, place.day);
	const Json& metrics = entry.at("live_metrics");
	Html out = html(R"(<section class="panel"><div class="toolbar"><h2>{}</h2>{}</div>{}</section>)", calendar_day(place.day), weather_tag(visit, place.day), writing_part(place, entry, state));
	out += outside_sections(visit, place.day);
	out += html(R"(<section class="panel">{}{}</section>)", notes_form(entry, place.day), improve_form(place.day));
	out += browsing_view(place.day, metrics);
	out += work_view(visit, place, entry, state);
	out += health_view(visit, place.day, metrics);
	return out;
}

Html day_progress(const Visit& visit, const DiaryPlace& place, const WritingQueue& queue) {
	const Json entry = visit.get("/api/diary/" + path_part(place.day));
	const WritingState state = WritingState::of(queue.days, entry, place.day);
	return html("{}{}", writing_part(place, entry, state), commits_part(place, entry, state));
}

}
