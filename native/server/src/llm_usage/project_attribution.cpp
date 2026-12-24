// Domain: llm-observatory
#include "llm_usage/project_attribution.hpp"

#include <algorithm>

#include <portus/aws.hpp>
#include <portus/text.hpp>

#include "js/lower_case.hpp"
#include "llm_usage/git_repository.hpp"
#include "llm_usage/log_lines.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

constexpr std::string_view kUpdateMark = "[Cc policy update]";
constexpr std::string_view kRevisionMark = "[Cc policy revision:";
constexpr std::string_view kForgetMark = "前版の対象固有案内は無効";
constexpr const char* kUnknownName = "未判定";
constexpr std::size_t kKeyLength = 24;

//利用者の発言の本文
std::string user_text(const Json& row) {
	const Json& payload = row.at("payload");
	const Json* content = nullptr;
	if (row.at("type").as_string() == "user") content = &row.at("message").at("content");
	else if (row.at("type").as_string() == "response_item" && payload.at("type").as_string() == "message" && payload.at("role").as_string() == "user") content = &payload.at("content");
	if (!content) return "";
	if (content->is_string()) return content->as_string();
	std::string out;
	bool is_first = true;
	for (const Json& item : content->items()) {
		if (!is_first) out += '\n';
		is_first = false;
		out += text_of(item.at("text")).value_or("");
	}
	return out;
}

//正規表現の . に当たらない字 (行の終わり) までの長さ
std::size_t line_length(std::string_view text) {
	return std::min({ text.size(), text.find('\n'), text.find('\r'), text.find("\u2028"), text.find("\u2029") });
}

std::size_t line_end_at(std::string_view text, std::size_t at) {
	if (text[at] == '\n' || text[at] == '\r') return 1;
	const std::string_view three = text.substr(at, 3);
	return three == "\u2028" || three == "\u2029" ? 3 : 0;
}

//name で始まる行の、残りの部分。/^name[ \t]*(.+)$/m の始めの 1 つ
std::optional<std::string> field_in(std::string_view policy, std::string_view name) {
	std::size_t at = 0;
	while (at <= policy.size()) {
		const std::string_view line = policy.substr(at, line_length(policy.substr(at)));
		if (line.starts_with(name) && line.size() > name.size()) return std::string(portus::ecma_trim(line.substr(name.size())));
		at += line.size();
		if (at >= policy.size()) break;
		at += line_end_at(policy, at);
	}
	return std::nullopt;
}

bool has_worktree_folder(std::string_view path) {
	return path.find("/.wt-") != std::string_view::npos || path.find("\\.wt-") != std::string_view::npos;
}

Project project_at(const std::string& root, bool is_declared) {
	std::string place = root;
	std::ranges::replace(place, '\\', '/');
	while (place.ends_with('/')) place.pop_back();
	//Windows の道は、大文字と小文字の違いを同じとみなす
	const bool has_drive = looks_absolute(place) && place[0] != '/';
	std::string name = place.substr(place.rfind('/') + 1);		//無ければ npos + 1 = 0
	return {
		.key = portus::sha256_hex(has_drive ? js::to_lower_case(place) : place).substr(0, kKeyLength),
		.name = name.empty() ? kUnknownName : std::move(name),
		.source = is_declared ? "declared-project" : "repository",
	};
}

}

void ProjectAttributor::observe(const Json& row) {
	const std::string text = user_text(row);
	std::size_t at = text.starts_with(kUpdateMark) ? 0 : text.find("\n" + std::string(kUpdateMark));
	const std::string next_mark = "\n" + std::string(kUpdateMark);
	while (at != std::string::npos) {
		const std::size_t start = at + (text[at] == '\n' ? 1 : 0) + kUpdateMark.size();
		const std::size_t end = std::min({ text.size(), text.find(kRevisionMark, start), text.find(next_mark, start) });
		read_policy(std::string_view(text).substr(start, end - start));
		at = text.find(next_mark, end);
	}
}

void ProjectAttributor::read_policy(std::string_view policy) {
	if (policy.find(kForgetMark) != std::string_view::npos) {
		declared_.reset();
		has_declaration_ = false;
	}
	std::optional<std::string> root = field_in(policy, "projectRoot:");
	if (!root) root = field_in(policy, "repo:");
	if (!root) return;
	declared_ = identify(*root, true);
	has_declaration_ = true;
}

std::optional<Project> ProjectAttributor::current(const std::optional<std::string>& cwd) {
	if (has_declaration_) return declared_;
	return cwd ? identify(*cwd, false) : std::nullopt;
}

std::optional<Project> ProjectAttributor::identify(const std::string& path, bool is_declared) {
	const auto [found, is_new] = known_.try_emplace({ is_declared, path });
	if (!is_new) return found->second;
	std::optional<std::string> root = repository_root(path);
	if (!root && is_declared && looks_absolute(path) && !has_worktree_folder(path)) root = path;
	if (root) found->second = project_at(*root, is_declared);
	return found->second;
}

}
