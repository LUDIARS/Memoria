#pragma once
//DB に入っている時刻の文字列を読む。SQLite の UTC の形と、時差の付いた ISO の形が混ざっている (server/diary.ts の parseSqliteUtc)
#include <cstdint>
#include <optional>
#include <string_view>

namespace memoria::server::diary {

//時差が書いてなければ UTC として読む。読めなければ nullopt
[[nodiscard]] std::optional<std::int64_t> parse_stored_time(std::string_view text);

//この PC の時間帯での時 (0〜23)
[[nodiscard]] std::optional<int> local_hour(std::string_view text);

}
