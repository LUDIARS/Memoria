// Domain: llm-observatory
#include "llm_usage/git_repository.hpp"

#include <filesystem>
#include <system_error>

#include <memoria/shared/path_text.hpp>
#include <memoria/shared/file_text.hpp>
#include <portus/text.hpp>

#include "js/utf8.hpp"

namespace memoria::server::llm_usage {

namespace fs = std::filesystem;

namespace {

constexpr int kMaxDepth = 32;
constexpr std::size_t kMaxMarkerBytes = 64 * 1024;

bool is_letter(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_slash(char c) {
	return c == '/' || c == '\\';
}

//調べられないときは、無いものとして進む
bool is_there(const fs::path& path) {
	std::error_code error;
	return fs::exists(path, error);
}

//path.resolve(base, text)。終わりの / は付けない
fs::path resolved(const fs::path& base, const std::string& text) {
	const fs::path joined = (base / shared::path_from_utf8(text)).lexically_normal();
	return joined.has_filename() || !joined.has_relative_path() ? joined : joined.parent_path();
}

std::string trimmed_file(const fs::path& path) {
	return std::string(portus::ecma_trim(shared::read_file(path, kMaxMarkerBytes).value_or("")));
}

//.git のファイルに書かれた "gitdir: …"。1 行だけのときに読む
std::optional<std::string> git_dir_in(const std::string& marker) {
	constexpr std::string_view kPrefix = "gitdir:";
	if (!marker.starts_with(kPrefix)) return std::nullopt;
	std::size_t at = kPrefix.size();
	while (const std::size_t space = js::whitespace_at(marker, at)) at += space;
	const std::string rest = marker.substr(at);
	return rest.empty() || rest.find_first_of("\r\n") != std::string::npos ? std::nullopt : std::optional(rest);
}

std::optional<fs::path> root_of_marker(const fs::path& directory, const fs::path& marker) {
	if (fs::is_directory(marker)) return directory;
	const std::optional<std::string> git_dir = git_dir_in(trimmed_file(marker));
	if (!git_dir) return std::nullopt;
	const fs::path git_path = resolved(directory, *git_dir);
	const fs::path common_file = git_path / "commondir";
	if (!is_there(common_file)) return directory;
	const fs::path common = resolved(git_path, trimmed_file(common_file));
	return common.filename() == ".git" ? common.parent_path() : directory;
}

}

bool looks_absolute(const std::string& path) {
	if (path.empty()) return false;
	return is_slash(path[0]) || (path.size() > 2 && is_letter(path[0]) && path[1] == ':' && is_slash(path[2]));
}

std::optional<std::string> repository_root(const std::string& path) {
	if (!looks_absolute(path)) return std::nullopt;
	try {
		if (!is_there(shared::path_from_utf8(path))) return std::nullopt;
		fs::path directory = resolved(fs::current_path(), path);
		for (int depth = 0; depth < kMaxDepth; ++depth) {
			if (const fs::path marker = directory / ".git"; is_there(marker)) {
				const std::optional<fs::path> root = root_of_marker(directory, marker);
				return root ? std::optional(shared::utf8_from_path(*root)) : std::nullopt;
			}
			fs::path parent = directory.parent_path();
			if (parent == directory) break;
			directory = std::move(parent);
		}
	} catch (const fs::filesystem_error&) {
		//読めないリポは、分からないものとして残す
	}
	return std::nullopt;
}

}
