// Domain: memo-and-diary
#pragma once
//DB に入っている時刻の文字列を読む。SQLite の UTC の形と、時差の付いた ISO の形が混ざっている (server/diary.ts の parseSqliteUtc)
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::diary {

//時差が書いてなければ UTC として読む。読めなければ nullopt
[[nodiscard]] std::optional<std::int64_t> parse_stored_time(std::string_view text);

//この PC の時間帯での時 (0〜23)
[[nodiscard]] std::optional<int> local_hour(std::string_view text);

//この PC の時間帯での "09:05"。読めなければ nullopt
[[nodiscard]] std::optional<std::string> local_clock(std::string_view text);

//new Date(text) の時刻を "09:05" にしたもの。時差が書いてなければこの PC の時間帯として読む。読めなければ、書いてある時と分
[[nodiscard]] std::string shown_clock(const std::string& text);

//text.slice(11, 16)。"2026-01-02 03:04:05" の、書いてあるとおりの時と分
[[nodiscard]] std::string written_clock(const std::string& text);

}
