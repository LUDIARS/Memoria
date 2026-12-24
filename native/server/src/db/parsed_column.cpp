// Domain: persistence
#include "db/parsed_column.hpp"

#include <cstddef>

namespace memoria::server::db {

portus::Json parsed_or_null(const portus::Json& text) {
	constexpr std::size_t kMaxDepth = 256;
	try {
		return text.is_string() ? portus::Json::parse(text.as_string(), kMaxDepth) : portus::Json();
	} catch (const portus::JsonError&) {
		return portus::Json();
	}
}

}
