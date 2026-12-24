// Domain: release-watch
#include <algorithm>
#include <optional>

#include "net/web_url.hpp"
#include "release_watch/release.hpp"

namespace memoria::server::release_watch {

namespace {

bool is_name(std::string_view text) {
	const auto is_allowed = [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-'; };
	return !text.empty() && std::ranges::all_of(text, is_allowed);
}

}

std::optional<GithubRepo> parse_github_repo(std::string_view url) {
	constexpr std::string_view kSuffix = ".git";
	const std::optional<net::WebUrl> parsed = net::parse_web_url(url);
	if (!parsed || parsed->hostname != "github.com" || !parsed->pathname.starts_with('/')) return std::nullopt;
	std::string_view path = std::string_view(parsed->pathname).substr(1);
	if (path.ends_with('/')) path.remove_suffix(1);
	const std::size_t slash = path.find('/');
	if (slash == std::string_view::npos) return std::nullopt;
	const std::string_view owner = path.substr(0, slash);
	std::string_view name = path.substr(slash + 1);
	if (name.size() > kSuffix.size() && name.ends_with(kSuffix)) name.remove_suffix(kSuffix.size());
	if (!is_name(owner) || !is_name(name)) return std::nullopt;
	return GithubRepo{ std::string(owner), std::string(name) };
}

}
