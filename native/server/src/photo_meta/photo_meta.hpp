// Domain: environment-sensing
#pragma once
//写真に書かれた撮影日時と位置を読む。Node 版の部品 (exifr 7.1.3) と同じ値を返す
#include <cstdint>
#include <optional>
#include <string_view>

namespace memoria::server::photo_meta {

struct PhotoMeta {
	std::optional<std::int64_t> taken_at_ms;
	std::optional<double> lat;
	std::optional<double> lon;
};

//壊れた写真や知らない形のファイルでは、読めたものだけを返す
[[nodiscard]] PhotoMeta read_photo_meta(std::string_view file);

}
