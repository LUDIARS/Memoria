// Domain: dev-throughput
#pragma once
//日本時間の暦日。集計の 1 日は日本時間の 0:00〜23:59:59 で、この PC の時間帯によらない
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace memoria::server::dev_throughput {

//"2026-01-02"
[[nodiscard]] std::string jst_day_of(std::int64_t epoch_ms);
//now_ms の日から count 日を、新しい順に
[[nodiscard]] std::vector<std::string> recent_jst_days(std::int64_t now_ms, std::size_t count);
//GitHub の検索の committer-date に渡す範囲 (両端を含む)
[[nodiscard]] std::string jst_day_range(const std::string& day);

}
