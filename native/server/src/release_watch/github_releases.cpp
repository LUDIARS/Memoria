// Domain: release-watch
#include <algorithm>
#include <stdexcept>
#include <utility>

#include <lapilli/url.hpp>
#include <portus/text.hpp>

#include "github/api_client.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/web_url.hpp"
#include "release_watch/fetch_releases.hpp"

namespace memoria::server::release_watch {

using portus::Json;

namespace {

constexpr const char* kGithubApi = "https://api.github.com";
constexpr std::size_t kMaxNotesBytes = 1024 * 1024;
//説明まで入った一覧は、1 件で 100 KB を超えることがある
constexpr std::size_t kMaxApiBytes = 24 * 1024 * 1024;
constexpr std::size_t kMaxPerPage = 100;

std::string github_token(const EnvLookup& env) {
	const std::optional<std::string> own = env("MEMORIA_GITHUB_TOKEN");
	return own ? *own : env("GITHUB_TOKEN").value_or("");
}

//GitHub の API なら鍵を付ける。説明の場所 (notes_url) はどこでも指せるので、ほかの相手には決して付けない
std::string fetch_text(const FetchDeps& deps, const std::string& url, const char* accept, std::size_t max_bytes) {
	net::PublicFetchOptions options;
	options.accept = accept;
	options.max_bytes = max_bytes;
	options.cancel = deps.stop;
	const std::optional<net::WebUrl> target = net::parse_web_url(url);
	if (!target || target->origin() != kGithubApi) return net::fetch_public_text(url, options, deps.network).text;
	if (const std::string token = github_token(deps.env); !token.empty()) options.extra_headers.emplace_back("Authorization", "Bearer " + token);
	return net::fetch_public_text(github::api_base(deps.env) + target->pathname + target->search, options, deps.network).text;
}

GithubRepo repo_of(const Source& source) {
	std::optional<GithubRepo> repo = parse_github_repo(source.url);
	if (!repo) throw std::runtime_error("not a github.com repository URL");
	return std::move(*repo);
}

Json fetch_list(const FetchDeps& deps, const GithubRepo& repo, const char* kind, std::size_t per_page) {
	const std::string url = std::string(kGithubApi) + "/repos/" + repo.owner + "/" + repo.name + "/" + kind + "?per_page=" + std::to_string(per_page);
	Json list = Json::parse(fetch_text(deps, url, "application/vnd.github+json", kMaxApiBytes));
	if (!list.is_array()) throw std::runtime_error(std::string("GitHub ") + kind + " response is not an array");
	return list;
}

std::string trimmed_text(const Json& value) {
	return std::string(portus::ecma_trim(value.as_string()));
}

std::string with_tag(std::string text, const std::string& tag) {
	const bool has_prefix = tag.starts_with('v') || tag.starts_with('V');
	const auto fill = [&text](std::string_view place, const std::string& value) {
		for (std::size_t at = text.find(place); at != std::string::npos; at = text.find(place, at + value.size())) text.replace(at, place.size(), value);
	};
	fill("{tag}", lapilli::url::encode_uri_component(tag));
	fill("{version}", lapilli::url::encode_uri_component(has_prefix ? tag.substr(1) : tag));
	return text;
}

std::string notes_of(const FetchDeps& deps, const Source& source, const std::string& tag) {
	if (!source.notes_url) return "";
	try {
		return js::slice_units(fetch_text(deps, with_tag(*source.notes_url, tag), "text/plain,*/*;q=0.5", kMaxNotesBytes), kMaxBodyUnits);
	} catch (const std::exception& error) {
		if (runtime::is_stopped(deps.stop)) throw runtime::Stopped{};
		return std::string("(release notes unavailable: ") + error.what() + ")";
	}
}

}

std::vector<Release> fetch_github_releases(const FetchDeps& deps, const Source& source, std::size_t limit) {
	const VersionFilter filter(source);
	//絞り込みで落ちる分を見込んで、多めに取る
	const Json list = fetch_list(deps, repo_of(source), "releases", std::min(kMaxPerPage, std::max<std::size_t>(limit * 10, 50)));
	std::vector<Release> out;
	for (const Json& item : list.items()) {
		const std::string tag = trimmed_text(js::property(item, "tag_name"));
		if (tag.empty() || js::truthy(item.at("draft")) || !js::truthy(item.at("html_url")) || !filter.accepts(tag)) continue;
		const Json& published = item.at("published_at");
		out.push_back({ tag, item.at("html_url").as_string(), js::string_only(published.is_null() ? item.at("created_at") : published), js::slice_units(item.at("body").as_string(), kMaxBodyUnits) });
	}
	if (out.size() > limit) out.erase(out.begin() + static_cast<std::ptrdiff_t>(limit), out.end());
	return out;
}

std::vector<Release> fetch_github_tags(const FetchDeps& deps, const Source& source, std::size_t limit) {
	const VersionFilter filter(source);
	const GithubRepo repo = repo_of(source);
	const Json list = fetch_list(deps, repo, "tags", std::min(kMaxPerPage, std::max<std::size_t>(limit * 6, 30)));
	std::vector<std::string> tags;
	for (const Json& item : list.items()) {
		std::string tag = trimmed_text(js::property(item, "name"));
		if (!tag.empty() && filter.accepts(tag)) tags.push_back(std::move(tag));
	}
	if (tags.size() > limit) tags.resize(limit);
	std::vector<Release> out;
	for (const std::string& tag : tags) {
		out.push_back({ tag, "https://github.com/" + repo.owner + "/" + repo.name + "/releases/tag/" + lapilli::url::encode_uri_component(tag), std::nullopt, notes_of(deps, source, tag) });
	}
	return out;
}

VersionFilter::VersionFilter(const Source& source) {
	if (source.include_pattern && !source.include_pattern->empty()) pattern_.emplace(*source.include_pattern);
}

bool VersionFilter::accepts(std::string_view version) const {
	return !pattern_ || pattern_->test(version);
}

}
