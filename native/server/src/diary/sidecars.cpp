// Domain: memo-and-diary
#include "diary/sidecars.hpp"

#include <cstddef>
#include <stdexcept>
#include <system_error>

#include <lapilli/fs.hpp>

#include "http/request.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kMaxDepth = 256;
constexpr std::size_t kMaxFileBytes = 256 * 1024 * 1024;

}

Json parse_large_column(const std::string& text) {
	portus::JsonParseLimits limits;
	limits.max_depth = kMaxDepth;
	limits.lone_surrogates = portus::JsonLoneSurrogate::keep;
	try {
		return Json::parse(text, limits);
	} catch (const portus::JsonError&) {
		return {};
	}
}

std::optional<std::filesystem::path> Sidecars::path_of(const std::string& date) const {
	if (!http::looks_like_date(date)) return std::nullopt;
	return directory_ / (date + ".json");
}

Json Sidecars::read(const std::string& date) const {
	const std::optional<std::filesystem::path> path = path_of(date);
	if (!path) return {};
	const lapilli::fs::ReadResult file = lapilli::fs::read_file(*path, kMaxFileBytes);
	if (file.status != lapilli::fs::ReadStatus::ok) return {};
	Json content = parse_large_column(file.bytes);
	return content.is_object() ? content : Json();
}

void Sidecars::write(const std::string& date, const SidecarPatch& patch) const {
	const std::optional<std::filesystem::path> path = path_of(date);
	if (!path) throw std::invalid_argument("diary: not a date: " + date);
	Json content = read(date);
	if (content.is_null()) content = Json::object();
	if (patch.metrics) content.set("metrics", *patch.metrics);
	if (patch.github_commits) content.set("github_commits", *patch.github_commits);
	lapilli::fs::write_file_atomic(*path, content.dump());
}

void Sidecars::remove(const std::string& date) const {
	std::error_code ignored;		//消せなくても、日記の行が無ければ読まれない
	if (const std::optional<std::filesystem::path> path = path_of(date)) std::filesystem::remove(*path, ignored);
}

}
