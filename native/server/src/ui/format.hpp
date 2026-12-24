// Domain: web-frontend
#pragma once
//API の値 (JSON) を、画面に出す文字にする
#include <cstdint>
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::ui {

inline constexpr std::string_view kNothing = "—";		//値が無いとき

//文字列はそのまま、数は JS と同じ書き方。null は空。markup に数を直に渡すと "3.000000" になるので、JSON の数は必ずここを通す
[[nodiscard]] std::string plain(const portus::Json& value);
//1234567 → "1,234,567"。小数は四捨五入
[[nodiscard]] std::string grouped(double value);
//小数の桁をそろえる (toFixed)
[[nodiscard]] std::string fixed(double value, int digits);

//DB と API の UTC の時刻を、この PC の時間帯で。空なら「—」、読めなければ元の文字
[[nodiscard]] std::string date_time(const portus::Json& utc);		//"2026/1/2 3:04:05"
[[nodiscard]] std::string date_only(const portus::Json& utc);		//"2026/1/2"
[[nodiscard]] std::string clock(const portus::Json& utc);			//"03:04"
//時刻の欄 (<input type="datetime-local">) に入れる、この PC の時間帯の "2026-01-02T03:04"。読めなければ空
[[nodiscard]] std::string input_time(const portus::Json& utc);
//1970 年からのミリ秒 (仕事の記録など)
[[nodiscard]] std::string date_time_of(double epoch_ms);

//"2026-01-02" → "2026/1/2 (金)"。読めなければ元の文字
[[nodiscard]] std::string calendar_day(std::string_view date);
//この PC の今日 ("2026-01-02")
[[nodiscard]] std::string today();
//日付を days 日ずらす。読めなければ今日から
[[nodiscard]] std::string shifted_day(std::string_view date, int days);

//"3時間前"。無ければ「—」、読めなければ元の文字、先の時刻なら日時
[[nodiscard]] std::string ago(const portus::Json& time, std::int64_t now_ms);

//95 → "1時間35分"
[[nodiscard]] std::string minutes(double value);
//ミリ秒 → "1.2s"・"2m 3s"
[[nodiscard]] std::string elapsed(double ms);

}
