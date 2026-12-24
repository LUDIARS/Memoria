// Domain: web-frontend
#pragma once
//使用量の数と時刻の書き方
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::llm_screen {

//12345 → "1.2万"。億・兆まで
[[nodiscard]] std::string compact(double value);
//10 ドルより小さければ小数 3 桁、大きければ 2 桁
[[nodiscard]] std::string usd(double value);
//0.123 → "12.3%"。null は「—」
[[nodiscard]] std::string percent(const portus::Json& rate);

//日本時間。秒で数えた時刻から
[[nodiscard]] std::string jst_input(std::int64_t epoch_seconds);		//時刻の欄に入れる "2026-01-02T03:04"
[[nodiscard]] std::string jst_day(std::int64_t epoch_seconds);			//"1/2"
[[nodiscard]] std::string jst_clock(std::int64_t epoch_seconds);		//"03:04"
//時刻の欄の値を、秒で数えた時刻に。形が違えば nullopt
[[nodiscard]] std::optional<std::int64_t> read_jst_input(std::string_view text);

//大きな数の札。note は下に小さく出す説明
[[nodiscard]] Html number_card(std::string_view label, const std::string& value, std::string_view note = {});
//料金の分からない分の断り。row は usage の集計
[[nodiscard]] std::string unpriced_note(const portus::Json& row);

}
