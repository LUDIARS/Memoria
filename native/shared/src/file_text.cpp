// Domain: native-foundation
#include "memoria/shared/file_text.hpp"

#include <fstream>
#include <ios>

namespace memoria::shared {

std::optional<std::string> read_file(const std::filesystem::path& path, std::size_t max_bytes) {
	std::ifstream in(path, std::ios::binary);
	if (!in) return std::nullopt;
	std::string out;
	char chunk[16 * 1024];
	while (in.read(chunk, sizeof chunk) || in.gcount() > 0) {
		out.append(chunk, static_cast<std::size_t>(in.gcount()));
		if (out.size() > max_bytes) return std::nullopt;
	}
	if (in.bad()) return std::nullopt;
	return out;
}

}
