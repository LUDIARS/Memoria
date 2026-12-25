// Domain: web-frontend
#include "ui/diary/month_view.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <map>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

//書いている日や週がある間だけ、暦を取り直す
constexpr std::string_view kWritingRefresh = "5";

using States = std::map<std::string, std::string, std::less<>>;		//日付 → 状態

//書いているのは、待ち行列にあるもの。行列に無い "pending" は、メモだけの日
void read_states(States& states, const Json& page, const char* key) {
	for (const Json& item : page.at("items").items()) {
		const std::string& status = item.at("status").as_string();
		states.insert_or_assign(item.at(key).as_string(), status == "pending" ? "memo" : status);
	}
}

void mark_writing(States& states, const Writings& writings) {
	for (const auto& [date, chain] : writings) states.insert_or_assign(date, "pending");
}

std::string status_of(const States& states, const std::string& date) {
	const auto found = states.find(date);
	return found == states.end() ? "" : found->second;
}

std::string_view mark_of(std::string_view status) {
	if (status == "done") return "✓";
	if (status == "pending") return "…";
	if (status == "memo") return "✎";
	return status == "error" ? "!" : "";
}

std::string_view label_of(std::string_view status) {
	if (status == "done") return "あり";
	if (status == "pending") return "生成中";
	if (status == "memo") return "メモだけ";
	return status == "error" ? "失敗" : "まだありません";
}

std::string_view time_class(const std::string& date, const std::string& now) {
	return date == now ? "today" : date > now ? "future" : "";
}

//"2026-03-07" → "03/07"
std::string month_and_day(const std::string& date) {
	return date.substr(5, 2) + "/" + date.substr(8);
}

Html month_bar(const DiaryPlace& place, const MonthDays& month) {
	const std::string now = today();
	return html(R"(<div class="toolbar month-bar"><a class="button ghost" href="{}" data-part="diary-calendar diary-weeks" title="前の月">◀</a><strong>{}年{}月</strong>
<a class="button ghost" href="{}" data-part="diary-calendar diary-weeks" title="次の月">▶</a><span class="grow"></span><a class="button ghost" href="{}" data-part="{}">今日</a></div>)",
		Link(place.with_month(month.previous).address()), month.year, month.number, Link(place.with_month(month.next).address()),
		Link(DiaryPlace::of_day(now).address()), kOpenParts);
}

}

Html calendar_view(const Visit& visit, const DiaryPlace& place, const MonthDays& month, const WritingQueue& queue) {
	constexpr std::array<const char*, 7> kWeekdays = { "日", "月", "火", "水", "木", "金", "土" };
	States states;
	read_states(states, visit.get(address("/api/diary", { { "month", place.month } })), "date");
	mark_writing(states, queue.days);

	Html cells;
	for (const char* weekday : kWeekdays) cells += html(R"(<span class="weekday">{}</span>)", weekday);
	for (int blank = 0; blank < month.first_weekday; ++blank) cells += html("<span></span>");
	const std::string now = today();
	for (int day = 1; day <= month.day_count; ++day) {
		std::array<char, 16> number{};
		std::snprintf(number.data(), number.size(), "-%02d", day);
		const std::string date = place.month + number.data();
		const std::string status = status_of(states, date);
		cells += html(R"(<a class="day {} {} {}" href="{}" data-part="{}" title="{}: {}">{}<span class="mark">{}</span></a>)",
			status, time_class(date, now), date == place.day ? "selected" : "", Link(place.with_day(date).address()), kOpenParts, date, label_of(status), day, mark_of(status));
	}
	const Following writing = follow_all(queue.days, kWritingRefresh);
	return html(R"(<section id="diary-calendar" class="panel" data-refresh="{}" data-chain="{}" data-from="{}">{}<div class="days">{}</div></section>)",
		writing.seconds, writing.chains, place.address(kProgressPath), month_bar(place, month), cells);
}

Html week_list_view(const Visit& visit, const DiaryPlace& place, const MonthDays& month, const WritingQueue& queue) {
	States states;
	//1 日が前の月からの週なら、その週報は前の月の一覧にある
	read_states(states, visit.get(address("/api/weekly", { { "month", month.previous } })), "week_start");
	read_states(states, visit.get(address("/api/weekly", { { "month", place.month } })), "week_start");
	mark_writing(states, queue.weeks);

	const std::string now = today();
	Html items;
	int number = 0;
	for (const std::string& monday : month.mondays) {
		const std::string status = status_of(states, monday);
		items += html(R"(<li><a class="{} {}" href="{}" data-part="{}">第{}週 ({}〜{})<span class="mark {}" title="{}">{}</span></a></li>)",
			monday == place.week ? "active" : "", time_class(monday, now), Link(place.with_week(monday).address()), kOpenParts, ++number, month_and_day(monday), month_and_day(shifted_day(monday, 6)),
			status, label_of(status), status.empty() ? "+" : mark_of(status));
	}
	const Following writing = follow_all(queue.weeks, kWritingRefresh);
	return html(R"(<details id="diary-weeks" class="panel side" data-refresh="{}" data-chain="{}" data-from="{}" open><summary>📆 週報</summary><ul class="side-list">{}</ul></details>)",
		writing.seconds, writing.chains, place.address(kProgressPath), items);
}

}
