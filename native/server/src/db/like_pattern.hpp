// Domain: native-foundation
#pragma once
#include <string>
#include <string_view>

namespace memoria::server::db {

//LIKE ? ESCAPE '\\' に渡す、text をどこかに含むという条件。% と _ も、ただの文字として探す
[[nodiscard]] inline std::string containing(std::string_view text) {
	std::string out = "%";
	for (const char c : text) {
		if (c == '%' || c == '_' || c == '\\') out += '\\';
		out += c;
	}
	return out + "%";
}

}
