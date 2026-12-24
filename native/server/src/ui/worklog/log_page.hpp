// Domain: web-frontend
#pragma once
//ログの画面に共通の形: 上に日付の送りとその日のまとめ、下に記録
#include <string>
#include <string_view>

#include <portus/http.hpp>

#include "ui/page.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::worklog_screen {

//中のタブの番地 ("github" → "/ui/worklog/github")
[[nodiscard]] std::string path_of(std::string_view sub);
//見ている日。"2026-01-02" の形の、暦にある日でなければ今日
[[nodiscard]] std::string asked_date(const Visit& visit);
//その日の、この中のタブの番地
[[nodiscard]] std::string day_address(std::string_view sub, const std::string& date);

struct DayLog {
	std::string_view sub;
	std::string date;
	std::string summary;		//日付の右に出す、その日のまとめ
	Html body;
};
[[nodiscard]] portus::Reply show_day(const Visit& visit, const DayLog& log);
//日付を選ばない中のタブ
[[nodiscard]] Page plain_page(std::string_view sub, Html body);

}
