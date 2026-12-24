// Domain: web-frontend
#include "ui/diary/ai_notes_view.hpp"

#include <cstddef>
#include <vector>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/diary/diary_place.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

Html day_row(const Json& day) {
	const std::string& date = day.at("date").as_string();
	const double count = day.at("articleCount").as_number();
	return html(R"(<li id="note-{}"><div class="toolbar"><a href="{}">{}</a>{}<span class="result muted"></span><span class="grow"></span>
<form class="inline make-note" method="post" action="/ui/diary/{}/ai-note" data-part="note-{}?"><button class="ghost small" data-while="生成中…">この日を生成</button></form></div></li>)",
		date, Link(DiaryPlace::of_day(date).address()), calendar_day(date), count > 0 ? badge("記事 " + grouped(count) + " 本", "good") : badge("まだ"), date, date);
}

Html range_form(const NoteRange& range) {
	return html(R"(<form class="toolbar" method="get" action="{}" data-auto data-part="note-days"><label>開始 <input type="date" name="from" value="{}"></label>
<label>終了 <input type="date" name="to" value="{}"></label><label class="check"><input type="checkbox" name="all" value="1" {}> 生成済みの日も並べる</label></form>)", Link(kAiNotesPath), range.from, range.to, checked(range.has_made_days));
}

}

Html ai_notes_view(const Visit& visit, const NoteRange& range) {
	const Json found = visit.get(address("/api/ai/digest/candidates", { { "from", range.from }, { "to", range.to } }));
	const auto& days = found.at("days").items();
	Html rows;
	std::size_t shown = 0;
	//API は新しい順。作るのは古い順
	for (std::size_t back = days.size(); back > 0; --back) {
		const Json& day = days[back - 1];
		if (!range.has_made_days && day.at("articleCount").as_number() > 0) continue;
		rows += day_row(day);
		++shown;
	}
	const Html nothing = shown == 0 ? empty_note(days.empty() ? "この期間に日記はありません。" : "この期間の日は、全部もう生成済みです。") : Html();
	//続けて作るボタンは diary.js が出す
	return html(R"(<p><a href="/ui/diary">◀ 日記へ戻る</a></p><section class="panel"><h2>📝 AIノートをまとめて生成</h2>
<p class="muted">日記のある日の作業ログから、🤖 AI タブの「AI記事」に出る記事を作ります。1 日に数分かかることがあります。続けて作る間は、この画面を開いたままにしてください。</p>{}
<div id="note-days"><p>対象 {} 日 <span class="muted">(日記のある日 {} 日)</span></p><div class="actions" id="make-notes" hidden><button type="button" class="start">古い順に全部を生成</button><button type="button" class="ghost stop" hidden>停止</button><span class="muted progress-text"></span></div>
{}<ul class="rows">{}</ul></div></section>)", range_form(range), shown, days.size(), nothing, rows);
}

}
