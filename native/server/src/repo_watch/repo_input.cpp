// Domain: concordia-integration
#include "repo_watch/repo_input.hpp"

#include <algorithm>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::repo_watch {

namespace {

constexpr std::string_view kGitSuffix = ".git";

//頭が prefix (小文字) なら、それを除く。大文字と小文字は区別しない
bool skip_prefix(std::string_view& text, std::string_view prefix) {
	if (portus::to_lower(text.substr(0, prefix.size())) != prefix) return false;
	text.remove_prefix(prefix.size());
	return true;
}

std::string_view without_git_suffix(std::string_view name) {
	const bool has_suffix = name.size() >= kGitSuffix.size() && portus::to_lower(name.substr(name.size() - kGitSuffix.size())) == kGitSuffix;
	return has_suffix ? name.substr(0, name.size() - kGitSuffix.size()) : name;
}

Repo make_repo(std::string_view owner, std::string_view name) {
	return { std::string(portus::ecma_trim(owner)), std::string(without_git_suffix(portus::ecma_trim(name))) };
}

bool has_line_break(std::string_view text) {
	return text.find_first_of("\n\r") != std::string_view::npos || text.find("\u2028") != std::string_view::npos || text.find("\u2029") != std::string_view::npos;
}

//git@github.com:owner/name.git。name には / も入る
std::optional<Repo> from_ssh(std::string_view text) {
	if (!skip_prefix(text, "git@github.com:")) return std::nullopt;
	const std::size_t slash = text.find('/');
	if (slash == 0 || slash == std::string_view::npos) return std::nullopt;
	std::string_view name = text.substr(slash + 1);
	if (name.empty() || has_line_break(name)) return std::nullopt;
	if (name.size() > kGitSuffix.size()) name = without_git_suffix(name);
	return make_repo(text.substr(0, slash), name);
}

std::optional<Repo> from_url(std::string_view text) {
	if (!skip_prefix(text, "https://")) skip_prefix(text, "http://");
	skip_prefix(text, "www.");
	if (!skip_prefix(text, "github.com/")) return std::nullopt;
	const std::size_t slash = text.find('/');
	if (slash == 0 || slash == std::string_view::npos) return std::nullopt;
	const std::string_view rest = text.substr(slash + 1);
	const std::string_view name = rest.substr(0, rest.find_first_of("/#?"));
	if (name.empty()) return std::nullopt;
	return make_repo(text.substr(0, slash), name);
}

bool is_letter_or_digit(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

bool is_plain_name(std::string_view name) {
	return !name.empty() && is_letter_or_digit(name.front()) && std::ranges::all_of(name, [](char c) { return is_letter_or_digit(c) || c == '_' || c == '.' || c == '-'; });
}

std::optional<Repo> from_shorthand(std::string_view text) {
	const std::size_t slash = text.find('/');
	if (slash == std::string_view::npos) return std::nullopt;
	const std::string_view owner = text.substr(0, slash);
	const std::string_view name = text.substr(slash + 1);
	if (!is_plain_name(owner) || !is_plain_name(name)) return std::nullopt;
	const bool ends_exactly = portus::ends_with(name, kGitSuffix);		//省略した書き方の .git は小文字だけ
	return make_repo(owner, ends_exactly ? without_git_suffix(name) : name);
}

}

ParsedRepo parse_repo_input(std::string_view raw) {
	const std::string_view input = portus::ecma_trim(raw);
	if (input.empty()) return { std::nullopt, "リポジトリ URL または owner/name を入力してください" };
	std::optional<Repo> repo = from_ssh(input);
	if (!repo) repo = from_url(input);
	if (!repo) repo = from_shorthand(input);
	if (!repo) return { std::nullopt, "GitHub の URL か owner/name 形式で入力してください" };
	return { std::move(repo), "" };
}

}
