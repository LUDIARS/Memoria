// Domain: web-frontend
#pragma once
//日記の見ている場所 (月と、開いている日か週)。番地のクエリと行き来する
#include <string>
#include <vector>

#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

inline constexpr const char* kPath = "/ui/diary";
//書いている間に取り直す、軽い画面 (暦と、書いている所だけ)
inline constexpr const char* kProgressPath = "/ui/diary/progress";
//日や週を開いたときに差し替える場所
inline constexpr const char* kOpenParts = "diary-calendar diary-weeks diary-opened";

struct DiaryPlace {
	std::string month;		//"2026-03"
	std::string day;		//開いている日。無ければ空
	std::string week;		//開いている週の月曜。無ければ空

	//月が書いていなければ、開いている日か週の月、それも無ければ今月
	[[nodiscard]] static DiaryPlace read(const Visit& visit);
	[[nodiscard]] static DiaryPlace of_day(const std::string& date);
	[[nodiscard]] static DiaryPlace of_week(const std::string& monday);

	[[nodiscard]] std::string address(const char* path = kPath) const;
	[[nodiscard]] DiaryPlace with_month(std::string other) const;
	[[nodiscard]] DiaryPlace with_day(std::string date) const;
	[[nodiscard]] DiaryPlace with_week(std::string monday) const;
	[[nodiscard]] DiaryPlace closed() const;
};

//1 か月の並び
struct MonthDays {
	int year = 0;
	int number = 0;							//1〜12
	int first_weekday = 0;					//1 日の曜日。0 = 日曜
	int day_count = 0;
	std::string previous;					//前の月と次の月
	std::string next;
	std::vector<std::string> mondays;		//この月の日を含む週の月曜。1 日が前の月からの週なら、前の月の日になる

	//month は "2026-03" の形
	[[nodiscard]] static MonthDays of(const std::string& month);
};

}
