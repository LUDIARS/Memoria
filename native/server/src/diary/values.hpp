// Domain: memo-and-diary
#pragma once
//日記の集計で何度も使う、JSON の値の読み方
#include <portus/json.hpp>

#include "js/coerce.hpp"

namespace memoria::server::diary {

//value || null
[[nodiscard]] inline portus::Json or_null(const portus::Json& value) {
	return js::truthy(value) ? value : portus::Json();
}

}
