// Domain: environment-sensing
#pragma once
//Exif の本体 (TIFF の形) から、撮影日時と位置を読む
#include "photo_meta/byte_view.hpp"
#include "photo_meta/photo_meta.hpp"

namespace memoria::server::photo_meta {

//日時のある区画と位置のある区画は、片方が壊れていても、もう片方を読む。最初の目次が壊れていれば Unreadable
[[nodiscard]] PhotoMeta read_tiff(ByteView body);

}
