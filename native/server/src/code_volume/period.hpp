// Domain: code-volume
#pragma once
//集計する月。"2026-01" の形で、境目は日本時間
#include <string>
#include <string_view>
#include <vector>

namespace memoria::server::code_volume {

//形が違えば std::invalid_argument。前後の空白は無視する
void check_month(std::string_view month);
[[nodiscard]] int days_in_month(std::string_view month);
//時刻の文字列の、日本時間での月。読めなければ std::invalid_argument
[[nodiscard]] std::string month_of(std::string_view time);

//検索に渡す日付の範囲 (両端を含む)
struct DateRange {
	std::string from;
	std::string to;
};
//GitHub の検索は 1 つの問いで 1,000 件までなので、1 週間ずつに分ける。検索は UTC で切るので、月の前後 1 日も足す
[[nodiscard]] std::vector<DateRange> search_ranges(std::string_view month);
//1 日ずつに分ける
[[nodiscard]] std::vector<DateRange> split_by_day(const DateRange& range);

}
