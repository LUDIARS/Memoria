// Domain: dev-throughput
#include <algorithm>
#include <chrono>
#include <set>
#include <string_view>
#include <utility>

#include <lapilli/js_math.hpp>
#include <lapilli/url.hpp>
#include <portus/text.hpp>

#include "dev_throughput/counts.hpp"
#include "dev_throughput/jst_day.hpp"
#include "github/code_files.hpp"
#include "js/coerce.hpp"

namespace memoria::server::dev_throughput {

using portus::Json;

namespace {

constexpr std::chrono::seconds kTimeout{ 20 };
constexpr std::size_t kPerPage = 100;
constexpr int kMaxSearchPages = 10;		//検索は 1,000 件まで
constexpr double kMaxSearchHits = 1'000;
constexpr int kMaxFilePages = 30;		//ファイルの一覧は 3,000 件まで

struct CommitRef {
	std::string repo;
	std::string sha;
	auto operator<=>(const CommitRef&) const = default;
};

bool is_count(const Json& value) {
	return value.is_number() && lapilli::js_math::js_is_safe_integer(value.as_number()) && value.as_number() >= 0;
}

portus::FetchResponse ask(const GithubSearch& search, const std::string& path) {
	return github::get(search.client, path, std::chrono::steady_clock::now() + kTimeout);
}

Json json_of(const portus::FetchResponse& response) {
	return Json::parse(portus::utf8_decode_lossy(response.body));
}

std::string search_words(const GithubSearch& search, const std::string& day, const char* more) {
	return lapilli::url::encode_uri_component("org:" + search.org + " committer-date:" + jst_day_range(day) + more);
}

portus::FetchResponse ask_details(const GithubSearch& search, const std::string& path) {
	portus::FetchResponse response = ask(search, path);
	if (response.status == 403 || response.status == 429) throw GithubRateLimitError("GitHub の取得制限 (HTTP " + std::to_string(response.status) + ")");
	if (!response.ok()) throw std::runtime_error("GitHub HTTP " + std::to_string(response.status));
	return response;
}

bool is_sha(std::string_view text) {
	const auto is_hex = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); };
	return text.size() >= 40 && text.size() <= 64 && std::ranges::all_of(text, is_hex);
}

//"owner/name"
bool is_repo_name(std::string_view text) {
	const auto is_name = [](std::string_view name) {
		const auto is_allowed = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '.' || c == '-'; };
		return !name.empty() && std::ranges::all_of(name, is_allowed);
	};
	const std::size_t slash = text.find('/');
	return slash != std::string_view::npos && is_name(text.substr(0, slash)) && is_name(text.substr(slash + 1));
}

CommitRef read_ref(const Json& hit) {
	const std::string& sha = js::property(hit, "sha").as_string();
	const std::string& repo = hit.at("repository").at("full_name").as_string();
	if (!is_sha(sha) || !is_repo_name(repo)) throw std::runtime_error("GitHub のコミット参照が不正です");
	return { repo, sha };
}

//その日のコミットを全部。見つかった順
std::vector<CommitRef> find_commits(const GithubSearch& search, const std::string& day, const std::function<void()>& pause) {
	std::vector<CommitRef> found;
	std::set<CommitRef> known;
	std::optional<double> expected;
	for (int page = 1; page <= kMaxSearchPages; ++page) {
		if (page > 1) pause();
		const Json body = json_of(ask_details(search, "/search/commits?per_page=" + std::to_string(kPerPage) + "&page=" + std::to_string(page) + "&q=" + search_words(search, day, " merge:false") + "&sort=committer-date&order=asc"));
		const Json& total = js::property(body, "total_count");
		const Json& items = body.at("items");
		if (!is_count(total) || !items.is_array()) throw std::runtime_error("GitHub の検索結果が不正です");
		if (js::truthy(body.at("incomplete_results")) || total.as_number() > kMaxSearchHits) throw std::runtime_error("GitHub のコミット検索が途中で打ち切られました");
		if (expected && *expected != total.as_number()) throw std::runtime_error("GitHub の検索結果が取得中に変わりました");
		expected = total.as_number();
		for (const Json& item : items.items()) {
			CommitRef ref = read_ref(item);
			if (known.insert(ref).second) found.push_back(std::move(ref));
		}
		if (static_cast<double>(found.size()) == *expected) return found;
		if (items.items().size() < kPerPage) break;
	}
	throw std::runtime_error("GitHub のコミット一覧を取得しきれませんでした");
}

double fetch_additions(const GithubSearch& search, const CommitRef& commit) {
	double total = 0;
	for (int page = 1; page <= kMaxFilePages; ++page) {
		const portus::FetchResponse response = ask_details(search, "/repos/" + commit.repo + "/commits/" + commit.sha + "?per_page=" + std::to_string(kPerPage) + "&page=" + std::to_string(page));
		const Json body = json_of(response);
		const Json& files = js::property(body, "files");
		if (!files.is_array()) throw std::runtime_error("GitHub のファイル一覧がありません");
		for (const Json& file : files.items()) {
			const Json& name = js::property(file, "filename");
			if (!name.is_string() || !is_count(file.at("additions"))) throw std::runtime_error("GitHub の追加行数が不正です");
			if (github::is_code_file(name.as_string())) total += file.at("additions").as_number();
		}
		//ちょうど上限まであれば、続きが切られているかもしれない
		if (page == kMaxFilePages && files.items().size() == kPerPage) throw std::runtime_error("GitHub のファイル数上限に達しました");
		if (response.headers.combined("link").value_or("").find("rel=\"next\"") == std::string::npos) return total;
	}
	throw std::runtime_error("GitHub のファイル一覧を取得しきれませんでした");
}

}

double count_commits(const GithubSearch& search, const std::string& day) {
	const portus::FetchResponse response = ask(search, "/search/commits?per_page=1&q=" + search_words(search, day, ""));
	if (response.status == 403 || response.status == 429) throw GithubRateLimitError("GitHub の検索が上限に達しました (HTTP " + std::to_string(response.status) + ")");
	if (!response.ok()) throw std::runtime_error("GitHub が HTTP " + std::to_string(response.status) + " を返しました");
	const Json body = json_of(response);
	const Json& total = js::property(body, "total_count");
	if (!total.is_number()) throw std::runtime_error("GitHub の検索結果に total_count がありません");
	if (body.at("incomplete_results") == Json(true)) throw std::runtime_error("GitHub の検索が途中で打ち切られました (" + day + ")");
	return total.as_number();
}

double count_code_additions(const GithubSearch& search, const std::string& day, const AdditionsCache& cache, const std::function<void()>& pause) {
	double total = 0;
	for (const CommitRef& commit : find_commits(search, day, pause)) {
		std::optional<double> additions = cache.read(commit.repo, commit.sha);
		if (!additions) {
			additions = fetch_additions(search, commit);
			cache.save(commit.repo, commit.sha, *additions);
		}
		total += *additions;
	}
	return total;
}

}
