// Domain: llm-observatory
#include "llm_usage/remaining.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "chains/number_text.hpp"
#include "js/ascii_integer.hpp"
#include "net/known_service.hpp"
#include "net/web_url.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

constexpr std::int64_t kHour = 60 * 60;
constexpr std::int64_t kDay = 24 * kHour;
constexpr std::array<std::pair<std::string_view, std::int64_t>, 5> kRanges{ { { "3m", 90 * kDay }, { "1m", 30 * kDay }, { "1w", 7 * kDay }, { "1d", kDay }, { "1h", kHour } } };
constexpr const char* kDefaultRange = "1w";
constexpr std::size_t kMaxPoints = 100'000;
constexpr int kTimeoutMs = 8'000;
constexpr std::size_t kMaxChainPoints = 1'000;		//1 点は 200 バイトまで。封筒に入るのは 256 KiB まで
constexpr std::size_t kMaxAnswerBytes = 64 * 1024 * 1024;

std::int64_t parse_start(const std::string& text, std::int64_t now) {
	constexpr std::size_t kMaxDigits = 15;		//今より後の数は、どれも断る
	const bool is_number = !text.empty() && std::ranges::all_of(text, [](char c) { return c >= '0' && c <= '9'; });
	const std::string digits = is_number ? text.substr(std::min(text.find_first_not_of('0'), text.size() - 1)) : "";
	const auto start = digits.size() > kMaxDigits ? std::nullopt : js::parse_ascii_integer<std::int64_t>(digits);
	if (!start || *start > now) throw InvalidSpan("開始日時は現在以前の日時を指定してください");
	return *start;
}

bool is_finite_number(const Json* value) {
	return value && value->is_number() && std::isfinite(value->as_number());
}

bool is_point(const Json& row) {
	const Json* const at = row.find("ts");
	const Json* const plan = row.find("plan");
	if (!is_finite_number(at) || at->as_number() <= 0 || !row.at("provider").is_string() || !plan || !(plan->is_null() || plan->is_string())) return false;
	return std::ranges::all_of(std::array{ "used5hPct", "usedWeeklyPct", "reset5hAt", "resetWeeklyAt" }, [&](const char* name) {
		const Json* const value = row.find(name);
		return value && (value->is_null() || is_finite_number(value));
	});
}

//つなぐ先。使えなければ RemainingRefusal
std::string concordia_origin(const EnvLookup& env) {
	const auto unusable = [](const char* reason) { return RemainingRefusal("not-configured", false, reason); };
	const std::optional<std::string> written = env("CONCORDIA_URL");
	const std::string base = written ? *written : env("MEMORIA_CONCORDIA_URL").value_or("");
	if (base.empty()) throw unusable("Concordia の接続先 (CONCORDIA_URL) が設定されていません");
	const std::optional<net::WebUrl> url = net::parse_web_url(base);
	if (!url) throw std::runtime_error("Invalid URL");
	if (!net::is_http(*url) || !url->username.empty() || !url->password.empty()) throw unusable("Concordia の接続先の設定が不正です");
	return url->origin();
}

}

Span parse_span(const std::optional<std::string>& range, const std::optional<std::string>& from, std::int64_t now_ms) {
	const std::string name = range.value_or(kDefaultRange);
	const auto found = std::ranges::find(kRanges, name, &std::pair<std::string_view, std::int64_t>::first);
	if (found == kRanges.end()) throw InvalidSpan("表示期間は 3m / 1m / 1w / 1d / 1h から選んでください");
	Span span{ .range = name };
	span.now = now_ms / 1000;
	span.from = from ? parse_start(*from, span.now) : span.now - found->second;
	span.to = span.from + found->second;
	return span;
}

Json fetch_remaining(const Span& span, const EnvLookup& env, const runtime::StopFlag& stop) {
	const portus::FetchResponse response = net::call_service({
		.url = concordia_origin(env) + "/v1/cost/limit-timeseries?since=" + std::to_string(span.from), .headers = { { "Accept", "application/json" } }, .body = std::nullopt, .timeout_ms = kTimeoutMs, .max_answer_bytes = kMaxAnswerBytes,
	}, stop);
	if (!response.ok()) throw RemainingRefusal("concordia-unavailable", true, "Concordia が応答できませんでした (HTTP " + std::to_string(response.status) + ")");
	const Json body = net::service_json(response);
	const Json& written = body.at("points");
	if (!written.is_array() || written.items().size() > kMaxPoints || !std::ranges::all_of(written.items(), is_point)) {
		throw RemainingRefusal("invalid-answer", false, "Concordia の残量データの形式が不正です");
	}
	Json points = Json::array();
	const auto end = static_cast<double>(std::min(span.to, span.now));
	for (const Json& row : written.items()) {
		if (const double at = row.at("ts").as_number(); at < static_cast<double>(span.from) || at > end) continue;
		Json point = Json::object();
		for (const char* name : { "ts", "provider", "plan", "used5hPct", "usedWeeklyPct", "reset5hAt", "resetWeeklyAt" }) point.set(name, row.at(name));
		points.push_back(std::move(point));
	}
	return Json::object({ { "range", span.range }, { "from", span.from }, { "to", span.to }, { "now", span.now }, { "points", std::move(points) } });
}

std::optional<std::string> why_no_remaining(const EnvLookup& env) {
	try {
		(void)concordia_origin(env);
		return std::nullopt;
	} catch (const RemainingRefusal& refusal) {
		return refusal.what();
	} catch (const std::exception&) {
		return "Concordia の接続先の設定が不正です";
	}
}

Json remaining_for_chain(Json view) {
	std::map<std::string, std::vector<const Json*>> lines;		//契約ごと。古い順
	for (const Json& point : view.at("points").items()) lines[point.at("provider").as_string() + "\n" + point.at("plan").as_string()].push_back(&point);
	const std::size_t kept_per_line = std::max<std::size_t>(kMaxChainPoints / std::max<std::size_t>(lines.size(), 1), 1);
	std::set<const Json*> kept;
	for (const auto& [name, points] : lines) {
		const std::size_t every = (points.size() + kept_per_line - 1) / kept_per_line;
		for (std::size_t from_end = 0; from_end < points.size(); from_end += every) kept.insert(points[points.size() - 1 - from_end]);
	}
	Json points = Json::array();
	for (const Json& point : view.at("points").items()) {
		if (!kept.contains(&point)) continue;
		Json whole = point;
		for (const char* name : { "ts", "reset5hAt", "resetWeeklyAt" }) {
			if (whole.at(name).is_number()) whole.set(name, std::trunc(whole.at(name).as_number()));
		}
		points.push_back(std::move(whole));
	}
	view.set("points", std::move(points));
	return chains::numbers_as_text(view, { "used5hPct", "usedWeeklyPct" });
}

}
