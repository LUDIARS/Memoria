// Domain: github-access
#include "github/code_files.hpp"

#include <algorithm>
#include <array>
#include <string>

#include <portus/util.hpp>

namespace memoria::server::github {

namespace {

constexpr std::array<std::string_view, 42> kCodeExtensions = {
	"ts", "tsx", "mts", "cts", "js", "jsx", "mjs", "cjs", "cs", "c", "cc", "cpp", "cxx", "h", "hh", "hpp", "inl", "rs", "go", "py", "rb", "php", "java", "kt", "swift", "lua", "gd",
	"glsl", "hlsl", "wgsl", "shader", "compute", "vert", "frag", "vue", "svelte", "css", "scss", "html", "sh", "ps1", "sql",
};
//大文字と小文字を区別する
constexpr std::array<std::string_view, 16> kSkippedDirectories = {
	"node_modules", "dist", "build", "out", "vendor", "third_party", "ThirdParty", "Plugins", "generated", "Library", "Packages", ".next", "report", "reports", "artifacts", "sdk",
};
constexpr std::array<std::string_view, 5> kSkippedEndings = { ".min.js", ".min.css", ".g.cs", ".generated.cs", ".designer.cs" };

template <std::size_t N>
bool contains(const std::array<std::string_view, N>& list, std::string_view text) {
	return std::ranges::find(list, text) != list.end();
}

bool is_in_skipped_directory(std::string_view path) {
	for (std::size_t slash = path.find('/'); slash != std::string_view::npos; slash = path.find('/')) {
		if (contains(kSkippedDirectories, path.substr(0, slash))) return true;
		path.remove_prefix(slash + 1);
	}
	return false;
}

}

bool is_code_file(std::string_view written) {
	std::string path(written);
	std::ranges::replace(path, '\\', '/');
	const std::string lower = portus::to_lower(path);
	const std::size_t dot = lower.rfind('.');
	if (dot == std::string::npos || !contains(kCodeExtensions, std::string_view(lower).substr(dot + 1))) return false;
	const bool is_generated = std::ranges::any_of(kSkippedEndings, [&](std::string_view ending) { return lower.ends_with(ending); });
	return !is_generated && !is_in_skipped_directory(path);
}

}
