// Domain: environment-sensing
#pragma once
//HEIC と AVIF の箱 (ISO BMFF) をたどって、Exif の本体がある区間を探す
#include <optional>

#include "photo_meta/byte_view.hpp"

namespace memoria::server::photo_meta {

//Exif が無ければ nullopt。HEIC でも AVIF でもないものや壊れたものは Unreadable
[[nodiscard]] std::optional<ByteView> find_in_heif(const ByteView& file);

}
