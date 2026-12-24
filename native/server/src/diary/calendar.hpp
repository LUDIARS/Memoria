// Domain: memo-and-diary
#pragma once
//日記と週報の日付の計算。日付は "2026-01-02" の形で受け、月の長さを超えた日は翌月へ繰り越す (JS の Date と同じ)
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::diary {

struct DateRange {
	std::string start;
	std::string end;
};

//"2026-01" の月の、最初と最後の日
[[nodiscard]] DateRange month_range(std::string_view month);

struct Week {
	DateRange range;				//月曜から日曜
	std::string month;				//月曜のある月
	portus::Json week_in_month;		//その月の何番目の月曜か (1 から)。日付として読めなければ null
};

//date を含む週。日付として読めなければ、どの行にも当たらない "NaN-NaN-NaN" (Node 版と同じ)
[[nodiscard]] Week week_of(std::string_view date);

}
