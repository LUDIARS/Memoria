// Domain: clever-search
#include "clever_search/report.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <string_view>
#include <utility>

#include <lapilli/text.hpp>

#include "clever_search/query.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/lower_case.hpp"
#include "js/utf8.hpp"

namespace memoria::server::clever_search {

using portus::Json;

namespace {

constexpr std::size_t kRepresentatives = 5;
constexpr std::size_t kExcerptRadius = 110;
constexpr std::size_t kMonthLength = 7;		//"2026-01"
constexpr const char* kUnknownMonth = "日時不明";

struct Category {
	const char* key;
	const char* label;
};
constexpr std::array<Category, 5> kCategories = { {
	{ "development", "開発・活動ログ" }, { "conversation", "会話ログ" }, { "knowledge", "知識・調査" }, { "reflection", "日記・振り返り" }, { "action", "タスク・改善記録" },
} };

struct Count {
	std::string name;
	std::size_t count = 0;
};

//名前ごとの数。はじめに出てきた順
std::vector<Count> count_names(const std::vector<std::string>& names) {
	std::vector<Count> out;
	std::map<std::string, std::size_t> places;
	for (const std::string& name : names) {
		const auto [place, is_new] = places.try_emplace(name, out.size());
		if (is_new) out.push_back({ name, 0 });
		++out[place->second].count;
	}
	return out;
}

std::int64_t time_of(const Json& hit) {
	const std::string& text = hit.at("occurred_at").as_string();
	if (text.contains('T')) return js::parse_date(text).value_or(0);
	std::string iso = text;
	if (const std::size_t space = iso.find(' '); space != std::string::npos) iso[space] = 'T';
	return js::parse_date(iso + "Z").value_or(0);
}

void sort_newest_first(std::vector<Json>& hits) {
	std::vector<std::pair<std::int64_t, Json>> timed;
	timed.reserve(hits.size());
	for (Json& hit : hits) {
		const std::int64_t time = time_of(hit);
		timed.emplace_back(time, std::move(hit));
	}
	std::ranges::stable_sort(timed, [](const auto& a, const auto& b) { return a.first > b.first; });
	for (std::size_t i = 0; i < hits.size(); ++i) hits[i] = std::move(timed[i].second);
}

bool is_high_surrogate(char16_t unit) {
	return unit >= 0xD800 && unit <= 0xDBFF;
}

bool is_low_surrogate(char16_t unit) {
	return unit >= 0xDC00 && unit <= 0xDFFF;
}

//片割れのサロゲートも 3 バイトで残す (WTF-8)。Json はそれを JSON.stringify と同じ形で書く
std::string half_character(char16_t unit) {
	return { static_cast<char>(0xE0 | (unit >> 12)), static_cast<char>(0x80 | ((unit >> 6) & 0x3F)), static_cast<char>(0x80 | (unit & 0x3F)) };
}

//妥当な文字列から切り出したもの。片割れになるのは両端だけ
std::string text_of(std::u16string_view cut) {
	std::string head;
	std::string tail;
	if (!cut.empty() && is_low_surrogate(cut.front())) {
		head = half_character(cut.front());
		cut.remove_prefix(1);
	}
	if (!cut.empty() && is_high_surrogate(cut.back())) {
		tail = half_character(cut.back());
		cut.remove_suffix(1);
	}
	return head + lapilli::text::to_utf8(cut) + tail;
}

Json citation_of(const Json& hit, const std::string& normalized_query) {
	const std::string& title = hit.at("title").as_string();
	const Json& type = hit.at("source_type");
	Json citation = Json::object({ { "sourceType", type }, { "sourceId", hit.at("source_id") } });
	if (const Json* subtype = hit.find("source_subtype")) citation.set("sourceSubtype", *subtype);
	citation.set("title", title.empty() ? type.as_string() + " #" + hit.at("source_id").as_string() : title);
	citation.set("occurredAt", hit.at("occurred_at"));
	citation.set("excerpt", excerpt_of(title, hit.at("content").as_string(), normalized_query));
	citation.set("score", hit.at("score"));
	return citation;
}

//どれも同じ確からしさで選ぶ
Json sample(const std::vector<Json>& items, const std::function<std::size_t(std::size_t)>& pick) {
	std::vector<Json> chosen(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(std::min(items.size(), kRepresentatives)));
	for (std::size_t i = kRepresentatives; i < items.size(); ++i) {
		if (const std::size_t place = pick(i + 1); place < kRepresentatives) chosen[place] = items[i];
	}
	return Json(std::move(chosen));
}

std::string summary_of(const Category& category, const std::vector<Json>& citations, const Count& most) {
	const std::string& last = citations.front().at("occurredAt").as_string();
	const std::string span = citations.size() > 1 ? citations.back().at("occurredAt").as_string() + " 〜 " + last : last;
	return std::string(category.label) + "では " + std::to_string(citations.size()) + "件。中心は " + most.name + " (" + std::to_string(most.count) + "件)で、記録期間は " + span + "。";
}

std::optional<Json> category_report(const Category& category, const std::vector<Json>& hits, const std::string& normalized_query, const ReportOptions& options) {
	std::vector<Json> citations;
	std::vector<std::string> types;
	for (const Json& hit : hits) {
		if (hit.at("report_category").as_string() != category.key) continue;
		citations.push_back(citation_of(hit, normalized_query));
		types.push_back(hit.at("source_type").as_string());
	}
	if (citations.empty()) return std::nullopt;
	std::vector<Count> sources = count_names(types);
	const Count most = *std::ranges::max_element(sources, {}, &Count::count);		//同じ数なら、先に出てきたもの
	std::ranges::sort(sources, [](const Count& a, const Count& b) { return a.count != b.count ? a.count > b.count : a.name < b.name; });
	Json breakdown = Json::array();
	for (const Count& source : sources) breakdown.push_back(Json::object({ { "sourceType", source.name }, { "count", source.count } }));
	return Json::object({
		{ "key", category.key }, { "label", category.label }, { "count", citations.size() }, { "summary", summary_of(category, citations, most) },
		{ "firstOccurredAt", citations.back().at("occurredAt") }, { "lastOccurredAt", citations.front().at("occurredAt") },
		{ "sourceBreakdown", std::move(breakdown) }, { "representatives", sample(citations, options.pick) }, { "citations", Json(citations) },
	});
}

std::string month_of(const std::string& occurred_at) {
	constexpr std::string_view kShape = "0000-00";
	const bool has_month = occurred_at.size() >= kMonthLength && std::ranges::equal(kShape, occurred_at.substr(0, kMonthLength), [](char shape, char c) {
		return shape == '0' ? c >= '0' && c <= '9' : c == shape;
	});
	return has_month ? occurred_at.substr(0, kMonthLength) : kUnknownMonth;
}

Json timeline_of(const std::vector<Json>& hits) {
	std::map<std::string, std::size_t> months;
	for (const Json& hit : hits) ++months[month_of(hit.at("occurred_at").as_string())];
	Json out = Json::array();
	for (const auto& [month, count] : months) out.push_back(Json::object({ { "month", month }, { "count", count } }));
	return out;
}

std::string overall_summary(const std::string& query, const std::vector<Json>& categories, std::size_t total) {
	if (categories.empty()) return "「" + query + "」に一致する Memoria の記録は見つかりませんでした。";
	const Json* most = &categories.front();
	std::string parts;
	for (const Json& category : categories) {
		if (category.at("count").as_number() > most->at("count").as_number()) most = &category;
		parts += (parts.empty() ? "" : "、") + category.at("label").as_string() + " " + category.at("count").dump() + "件";
	}
	return "「" + query + "」に関する記録は合計 " + std::to_string(total) + "件です。最も多いのは" + most->at("label").as_string() + "で、内訳は " + parts + "。";
}

}

std::string excerpt_of(const std::string& title, const std::string& content, const std::string& normalized_query) {
	const std::string raw = js::collapse_whitespace(title + "\n" + content);
	if (raw.empty()) return "(本文なし)";
	const std::u16string units = lapilli::text::to_utf16(raw);
	const std::u16string haystack = lapilli::text::to_utf16(js::to_lower_case(raw));
	std::size_t match = std::u16string::npos;
	for (const std::string& term : terms_of(normalized_query)) match = std::min(match, haystack.find(lapilli::text::to_utf16(term)));
	if (match == std::u16string::npos) match = 0;
	const std::size_t start = std::min(units.size(), match > kExcerptRadius ? match - kExcerptRadius : 0);
	const std::size_t end = std::min(units.size(), match + lapilli::text::to_utf16(normalized_query).size() + kExcerptRadius);
	return (start > 0 ? "…" : "") + text_of(std::u16string_view(units).substr(start, end - std::min(start, end))) + (end < units.size() ? "…" : "");
}

Json build_report(const std::string& query, const std::string& normalized_query, std::vector<Json> hits, const ReportOptions& options) {
	sort_newest_first(hits);
	std::vector<Json> categories;
	std::size_t total = 0;
	for (const Category& category : kCategories) {
		std::optional<Json> report = category_report(category, hits, normalized_query, options);
		if (!report) continue;
		total += static_cast<std::size_t>(report->at("count").as_number());
		categories.push_back(std::move(*report));
	}
	const std::string summary = overall_summary(query, categories, total);
	return Json::object({
		{ "version", 1 }, { "query", query }, { "normalizedQuery", normalized_query }, { "totalHits", hits.size() }, { "summary", summary },
		{ "firstOccurredAt", hits.empty() ? Json() : hits.back().at("occurred_at") }, { "lastOccurredAt", hits.empty() ? Json() : hits.front().at("occurred_at") },
		{ "categories", Json(std::move(categories)) }, { "timeline", timeline_of(hits) },
		{ "createdAt", js::iso_string(static_cast<double>(options.now_ms)) }, { "searchElapsedMs", std::max(0.0, std::round(options.elapsed_ms)) },
	});
}

}
