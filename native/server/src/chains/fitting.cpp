// Domain: service-runtime
#include "chains/fitting.hpp"

namespace memoria::server::chains {

using portus::Json;

Json fitting_items(const Json& list, std::size_t max_bytes) {
	Json out = Json::array();
	std::size_t bytes = 0;
	for (const Json& item : list.items()) {
		bytes += item.dump().size() + 1;
		if (bytes > max_bytes) break;
		out.push_back(item);
	}
	return out;
}

std::string fitting_text(const std::string& text, std::size_t max_bytes) {
	if (text.size() <= max_bytes) return text;
	std::size_t end = max_bytes;
	while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;		//UTF-8 の続きのバイト
	return text.substr(0, end);
}

}
