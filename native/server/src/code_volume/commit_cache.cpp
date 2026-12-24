// Domain: code-volume
#include <limits>
#include <stdexcept>
#include <utility>

#include <lapilli/fs.hpp>
#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>

#include "code_volume/commits.hpp"

namespace memoria::server::code_volume {

using portus::Json;

namespace {

constexpr int kCacheVersion = 2;

}

CommitCache::CommitCache(std::filesystem::path path) : path_(std::move(path)) {
	if (!std::filesystem::exists(path_)) return;
	const std::optional<std::string> text = shared::read_file(path_, std::numeric_limits<std::size_t>::max());
	if (!text) throw std::runtime_error("cannot read " + shared::utf8_from_path(path_));
	const Json stored = Json::parse(*text);
	if (stored.at("version") != Json(kCacheVersion)) return;
	for (const Json& commit : stored.at("commits").items()) add(commit);
}

const Commit* CommitCache::find(const std::string& sha) const {
	const auto found = positions_.find(sha);
	return found == positions_.end() ? nullptr : &commits_[found->second];
}

void CommitCache::add(Commit commit) {
	const auto [found, added] = positions_.try_emplace(commit.at("sha").as_string(), commits_.size());
	if (added) commits_.push_back(std::move(commit));
	else commits_[found->second] = std::move(commit);
}

//途中で落ちても前の控えを壊さないように、書き切ってから置き換える
void CommitCache::save() const {
	lapilli::fs::write_file_atomic(path_, Json::object({ { "version", kCacheVersion }, { "commits", Json(commits_) } }).dump());
}

}
