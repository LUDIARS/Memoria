// Domain: dev-throughput
#include <lapilli/url.hpp>

#include "dev_throughput/counts.hpp"
#include "dev_throughput/jst_day.hpp"
#include "js/date_parse.hpp"
#include "net/known_service.hpp"
#include "net/web_url.hpp"

namespace memoria::server::dev_throughput {

using portus::Json;

namespace {

constexpr std::size_t kMaxAnswerBytes = 64 * 1024 * 1024;

}

std::vector<MergedPullRequest> fetch_merged_pull_requests(const EnvLookup& env, const runtime::StopFlag& stop) {
	const std::optional<net::WebUrl> base = net::parse_web_url(env("REVISOR_URL").value_or(""));
	if (!base || !net::is_http(*base)) throw std::runtime_error("Revisor の接続先 (REVISOR_URL) が設定されていません");
	const portus::FetchResponse response = net::call_service({
		.url = base->origin() + "/v1/local-prs?view=summary&state=merged", .headers = {}, .body = std::nullopt, .timeout_ms = 30'000, .max_answer_bytes = kMaxAnswerBytes,
	}, stop);
	if (!response.ok()) throw std::runtime_error("Revisor が HTTP " + std::to_string(response.status) + " を返しました");
	const Json body = net::service_json(response);
	const Json& list = body.at("pullRequests").is_array() ? body.at("pullRequests") : body;
	if (!list.is_array()) throw std::runtime_error("Revisor の一覧の形が想定と違います");
	std::vector<MergedPullRequest> merged;
	for (const Json& item : list.items()) {
		const Json& repository = item.at("repository");
		const Json& updated_at = item.at("updatedAt");
		if (repository.is_string() && updated_at.is_string() && item.at("status") == Json("merged")) merged.push_back({ repository.as_string(), updated_at.as_string() });
	}
	return merged;
}

std::map<std::string, MergeCount> count_merges(const std::vector<MergedPullRequest>& pull_requests, const std::vector<std::string>& days) {
	std::map<std::string, MergeCount> counts;
	for (const std::string& day : days) counts.emplace(day, MergeCount{});
	for (const MergedPullRequest& pull_request : pull_requests) {
		const std::optional<std::int64_t> at = js::parse_date(pull_request.updated_at);
		const auto found = at ? counts.find(jst_day_of(*at)) : counts.end();
		if (found == counts.end()) continue;
		MergeCount& count = found->second;
		count.total += 1;
		count.by_repo.set(pull_request.repository, count.by_repo.at(pull_request.repository).as_number() + 1);
	}
	return counts;
}

}
