// Domain: native-foundation
#pragma once
//時刻の文字列とミリ秒の行き来 (Date.parse と toISOString)
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::js {

//Date.parse(text)。V8 と同じく、ISO の形のほかに "Fri, 02 Jan 2026 03:04:05 +0900" や "2026/1/2 3:04 PM" なども読む。
//時差の無い日時は、この PC の時間帯として読む
[[nodiscard]] std::optional<std::int64_t> parse_date(std::string_view text);

//時計の表示 (それを UTC とみなしたミリ秒) を、この PC の時間帯の時刻として読み直す
[[nodiscard]] std::optional<std::int64_t> local_wall_to_utc(std::int64_t wall_ms);

//new Date(epoch_ms).toISOString()。Date に収まらない数は std::out_of_range (JS の RangeError)
[[nodiscard]] std::string iso_string(double epoch_ms);

}
