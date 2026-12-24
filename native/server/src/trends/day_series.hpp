// Domain: usage-trends
#pragma once
//「今日までの n 日」の、日ごとの並び
#include <cstdint>
#include <string>
#include <vector>

namespace memoria::server::trends {

//for (let i = days - 1; i >= 0; i--) today.setDate(today.getDate() - i) が指す日を、今日からのずれで並べる (古い順。days が整数なら最後は 0)
[[nodiscard]] std::vector<int> day_offsets(double days, std::int64_t now_ms);

//上の日付 ("2026-01-02"、この PC の時間帯)
[[nodiscard]] std::vector<std::string> day_names(double days, std::int64_t now_ms);

//(days - 1) × 24 時間前の日付。集める行の始まり
[[nodiscard]] std::string first_day(double days, std::int64_t now_ms);

}
