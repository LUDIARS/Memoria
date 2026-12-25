// Domain: service-runtime
#pragma once
//チェーンの結果 1 つは 256 KiB まで。長い一覧や文を、入るところまでにする
#include <cstddef>
#include <string>

#include <portus/json.hpp>

namespace memoria::server::chains {

inline constexpr std::size_t kFittingBytes = 200 * 1024;		//残りは、同じ結果のほかの項目の分

//list の頭から、max_bytes に入るだけ
[[nodiscard]] portus::Json fitting_items(const portus::Json& list, std::size_t max_bytes = kFittingBytes);
//text の頭から、max_bytes に入るだけ。文字の途中では切らない
[[nodiscard]] std::string fitting_text(const std::string& text, std::size_t max_bytes = kFittingBytes);

}
