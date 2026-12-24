// Domain: daily-briefing
#pragma once
//時計の表示。この PC の時間帯
#include <cstdint>
#include <string>

namespace memoria::server::briefing {

//"07"
[[nodiscard]] std::string two_digits(int number);
//"07:05"
[[nodiscard]] std::string clock_text(std::int64_t epoch_ms);

}
