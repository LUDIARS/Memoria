// Domain: environment-sensing
#pragma once
//写真の入れ物 (JPEG・PNG・HEIC / AVIF・TIFF) の中から、Exif の本体 (TIFF の形) がある区間を探す
#include <optional>
#include <string_view>

#include "photo_meta/byte_view.hpp"

namespace memoria::server::photo_meta {

//知っている形だが Exif が無ければ nullopt。知らない形や壊れたものは Unreadable
[[nodiscard]] std::optional<ByteView> find_exif(std::string_view file);

}
