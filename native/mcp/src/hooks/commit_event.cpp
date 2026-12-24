// Domain: plugin-framework
#include "hooks/commit_event.hpp"

#include <algorithm>
#include <chrono>
#include <initializer_list>
#include <string>
#include <utility>

#include <lapilli/process.hpp>
#include <portus/text.hpp>

#include "hooks/computer.hpp"
#include "js/text.hpp"

namespace memoria::mcp::hooks {

using portus::Json;

namespace {

constexpr std::size_t kMinShaSize = 7;
constexpr std::size_t kMaxBodyUnits = 4'000;
constexpr std::size_t kMaxFiles = 200;

//git の出力。文字コードはいつも UTF-8 にさせる (Windows の既定は Shift_JIS)。失敗なら空
std::string git(std::initializer_list<std::string> args) {
	lapilli::process::Spec spec;
	spec.argv = { "git", "-c", "i18n.logoutputencoding=utf-8", "-c", "i18n.commitencoding=utf-8" };
	spec.argv.insert(spec.argv.end(), args);
	spec.timeout = std::chrono::seconds(10);
	spec.stderr_tail_only = true;
	const lapilli::process::Result result = lapilli::process::run(spec);
	return result.ok() ? std::string(portus::ecma_trim(portus::utf8_decode_lossy(result.out))) : "";
}

Json or_null(const std::string& text) {
	return text.empty() ? Json() : Json(text);
}

std::vector<std::string> lines_of(const std::string& text) {
	std::vector<std::string> lines;
	for (std::size_t start = 0; start < text.size();) {
		const std::size_t end = std::min(text.find('\n', start), text.size());
		std::string line = text.substr(start, end - start);
		if (line.ends_with('\r')) line.pop_back();
		if (!line.empty()) lines.push_back(std::move(line));
		start = end + 1;
	}
	return lines;
}

}

std::optional<Json> commit_event() {
	const std::string sha = git({ "rev-parse", "HEAD" });
	if (sha.size() < kMinShaSize) return std::nullopt;
	const std::string subject = git({ "log", "-1", "--format=%s" });
	const std::string body = git({ "log", "-1", "--format=%B" });
	const std::string author = git({ "log", "-1", "--format=%an <%ae>" });
	const std::string committed_at = git({ "log", "-1", "--format=%cI" });
	const std::string branch = git({ "rev-parse", "--abbrev-ref", "HEAD" });
	const std::string directory = git({ "rev-parse", "--show-toplevel" });
	const std::string remote = git({ "config", "--get", "remote.origin.url" });
	std::vector<std::string> files = lines_of(git({ "diff-tree", "--no-commit-id", "--name-only", "-r", sha }));
	const std::size_t file_count = files.size();
	files.resize(std::min(file_count, kMaxFiles));

	std::string repo = directory;
	std::ranges::replace(repo, '\\', '/');
	repo = repo.substr(repo.rfind('/') + 1);
	Json event = Json::object({
		{ "kind", "git_commit" }, { "source", or_null(repo.empty() ? directory : repo) }, { "ref_id", sha }, { "content", subject.empty() ? "commit " + sha.substr(0, kMinShaSize) : subject },
	});
	if (!committed_at.empty()) event.set("occurred_at", committed_at);
	event.set("metadata", Json::object({
		{ "sha", sha }, { "branch", branch }, { "repo", directory.empty() ? Json() : Json(repo) }, { "repo_path", directory }, { "remote_url", or_null(remote) }, { "author", author },
		{ "committed_at", committed_at }, { "subject", subject }, { "body", body.empty() || body == subject ? Json() : Json(server::js::slice_units(body, kMaxBodyUnits)) },
		{ "files_changed", Json(Json::Array(files.begin(), files.end())) }, { "files_changed_total", file_count }, { "host", host_name() }, { "user", or_null(user_name()) },
	}));
	return event;
}

}
