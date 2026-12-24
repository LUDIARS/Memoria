// Domain: environment-sensing
#pragma once
//写真に書かれた日時の文字 ("2026:01:02 03:04:05")。時差は書かれていても見ず、この PC の時間帯として読む
#include <cstdint>
#include <optional>
#include <string_view>

namespace memoria::server::photo_meta {

//exifr と同じく、区切りは - : 空白のどれでもよい。日時にならなければ nullopt
[[nodiscard]] std::optional<std::int64_t> parse_written_time(std::string_view text);

}
