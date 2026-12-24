// Domain: web-frontend
#include "ui/diary/screens.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/diary/ai_notes_view.hpp"
#include "ui/diary/day_browsing_view.hpp"
#include "ui/diary/day_view.hpp"
#include "ui/diary/day_work_view.hpp"
#include "ui/diary/diary_help.hpp"
#include "ui/diary/diary_place.hpp"
#include "ui/diary/month_view.hpp"
#include "ui/diary/week_view.hpp"
#include "ui/diary/writing_state.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

using namespace diary_screen;

constexpr int kFirstFailure = 400;
constexpr int kNotFound = 404;

Reply show_page(const Visit& visit, const Html& body) {
	return visit.show({ .tab = "diary", .body = body, .styles = { "bar-charts.css", "diary.css" }, .scripts = { "diary.js" }, .help = help() });
}

Html opened_view(const Visit& visit, const DiaryPlace& place, const WritingQueue& queue) {
	if (!place.day.empty()) return day_view(visit, place, queue);
	return place.week.empty() ? empty_note("暦から日を選ぶと、その日の日記と集計が出ます。") : week_view(visit, place, queue);
}

Html ai_notes_link(const DiaryPlace& place, const MonthDays& month) {
	const std::string first = place.month + "-01";
	return html(R"(<a class="button ghost" href="{}" title="日記のある日の作業ログから、🤖 AI タブの記事をまとめて生成します">📝 AIノートをまとめて生成</a>)",
		Link(address(kAiNotesPath, { { "from", first }, { "to", shifted_day(first, month.day_count - 1) } })));
}

Reply show(Visit& visit) {
	const DiaryPlace place = DiaryPlace::read(visit);
	const MonthDays month = MonthDays::of(place.month);
	const WritingQueue queue = WritingQueue::read(visit);
	return show_page(visit, html(R"(<div class="diary-layout"><div class="diary-side">{}{}{}</div><div id="diary-opened">{}</div></div>)",
		calendar_view(visit, place, month, queue), week_list_view(visit, place, month, queue), ai_notes_link(place, month), opened_view(visit, place, queue)));
}

//書いている間に、数秒ごとに読まれる。暦と、書いている所だけ
Reply show_progress(Visit& visit) {
	const DiaryPlace place = DiaryPlace::read(visit);
	const MonthDays month = MonthDays::of(place.month);
	const WritingQueue queue = WritingQueue::read(visit);
	const Html opened = !place.day.empty() ? day_progress(visit, place, queue) : place.week.empty() ? Html() : week_view(visit, place, queue);
	return show_page(visit, html("{}{}{}", calendar_view(visit, place, month, queue), week_list_view(visit, place, month, queue), opened));
}

std::size_t offset_of(const Visit& visit) {
	const std::string text = visit.query("offset");
	std::size_t value = 0;
	const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
	return error == std::errc{} && end == text.data() + text.size() ? value : 0;
}

std::string date_of(const Visit& visit) {
	return visit.variable("date");
}

std::string api_of(const Visit& visit) {
	return "/api/diary/" + path_part(date_of(visit));
}

std::size_t total_of(const Json& page) {
	return static_cast<std::size_t>(std::max(0.0, page.at("total").as_number()));
}

//一覧の続き。JS が動かないときは、このまま 1 枚の画面になる
Reply show_list(const Visit& visit, const char* title, const Html& list) {
	return show_page(visit, html(R"(<p><a href="{}">◀ {} の日記へ戻る</a></p><section class="panel"><h2>{}</h2>{}</section>)", Link(DiaryPlace::of_day(date_of(visit)).address()), date_of(visit), title, list));
}

Reply show_bookmarks(Visit& visit) {
	const bool is_accessed = visit.query("kind") == "accessed";
	const std::size_t offset = offset_of(visit);
	const Json page = visit.get(address(api_of(visit) + "/bookmarks", { { "kind", is_accessed ? "accessed" : "created" }, { "offset", std::to_string(offset) }, { "limit", std::to_string(kSavedPageSize) } }));
	return show_list(visit, is_accessed ? "再訪したブックマーク" : "新規ブックマーク", bookmark_list(is_accessed ? BookmarkList::accessed : BookmarkList::created, date_of(visit), page.at("items"), offset, total_of(page)));
}

Reply show_digs(Visit& visit) {
	const std::size_t offset = offset_of(visit);
	const Json page = visit.get(address(api_of(visit) + "/digs", { { "offset", std::to_string(offset) }, { "limit", std::to_string(kSavedPageSize) } }));
	return show_list(visit, "当日のディグ調査", dig_list(date_of(visit), page.at("items"), offset, total_of(page)));
}

Reply show_activity(Visit& visit) {
	const std::size_t offset = offset_of(visit);
	const Json page = visit.get(address("/api/activity/events", { { "date", date_of(visit) }, { "limit", std::to_string(kActivityPageSize) }, { "offset", std::to_string(offset) } }));
	return show_list(visit, "開発活動", activity_list(date_of(visit), page.at("items"), offset, total_of(page)));
}

Reply back_to_day(const Visit& visit, const std::string& notice) {
	return visit.back(DiaryPlace::of_day(date_of(visit)).address(), notice);
}

Reply generate(Visit& visit) {
	visit.send("POST", api_of(visit) + "/generate", Json::object({ { "improve", "" } }));
	return back_to_day(visit, date_of(visit) + " の日記を生成キューに入れました");
}

Reply improve(Visit& visit) {
	const std::string wish = visit.form().trimmed("improve");
	if (wish.empty()) throw std::invalid_argument("直したいことを書いてから押してください");
	visit.send("POST", api_of(visit) + "/generate", Json::object({ { "improve", wish } }));
	return back_to_day(visit, date_of(visit) + " の日記を、書いた指示を足して生成キューに入れました");
}

Reply save_notes(Visit& visit) {
	visit.send("PATCH", api_of(visit), Json::object({ { "notes", visit.form().text("notes") } }));
	return back_to_day(visit, "メモを保存しました");
}

Reply erase_day(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return visit.go(DiaryPlace::of_day(date_of(visit)).closed().address(), "日記を削除しました");
}

Reply erase_section(Visit& visit) {
	const Reply erased = visit.call("DELETE", api_of(visit) + "/sections/" + path_part(visit.variable("source")));
	if (erased.status >= kFirstFailure && erased.status != kNotFound) (void)accepted_json(erased);		//断られたら、理由の画面にする
	return back_to_day(visit, "削除しました");
}

Reply make_ai_note(Visit& visit) {
	const Json made = visit.send("POST", "/api/ai/digest/run-now", Json::object({ { "date", date_of(visit) } }));
	return back_to_day(visit, date_of(visit) + ": AI記事 " + std::to_string(made.at("articles").items().size()) + " 本 / 記事ネタ " + std::to_string(made.at("seeds").items().size()) + " 件を生成しました。🤖 AI タブで見られます");
}

Reply show_ai_notes(Visit& visit) {
	const std::string month = today().substr(0, 7);
	const auto day_or = [&](const char* name, const std::string& fallback) { return visit.query(name).empty() ? fallback : visit.query(name); };
	return show_page(visit, ai_notes_view(visit, { .from = day_or("from", month + "-01"), .to = day_or("to", today()), .has_made_days = visit.query("all") == "1" }));
}

std::string week_of(const Visit& visit) {
	return visit.variable("week");
}

Reply generate_week(Visit& visit) {
	visit.send("POST", "/api/weekly/" + path_part(week_of(visit)) + "/generate");
	return visit.back(DiaryPlace::of_week(week_of(visit)).address(), week_of(visit) + " の週報を生成キューに入れました");
}

Reply erase_week(Visit& visit) {
	visit.send("DELETE", "/api/weekly/" + path_part(week_of(visit)));
	return visit.go(DiaryPlace::of_week(week_of(visit)).closed().address(), "週報を削除しました");
}

}

void add_diary_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.show(kProgressPath, show_progress);
	screens.show(kAiNotesPath, show_ai_notes);
	screens.show(path + "/{date}/bookmarks", show_bookmarks);
	screens.show(path + "/{date}/digs", show_digs);
	screens.show(path + "/{date}/activity", show_activity);
	screens.act(path + "/{date}/generate", generate);
	screens.act(path + "/{date}/improve", improve);
	screens.act(path + "/{date}/notes", save_notes);
	screens.act(path + "/{date}/ai-note", make_ai_note);
	screens.act(path + "/{date}/delete", erase_day);
	screens.act(path + "/{date}/sections/{source}/delete", erase_section);
	screens.act(path + "/weeks/{week}/generate", generate_week);
	screens.act(path + "/weeks/{week}/delete", erase_week);
}

}
