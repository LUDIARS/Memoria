// Domain: word-clouds
#include "word_clouds/merge.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/lower_case.hpp"

namespace memoria::server::word_clouds {

using portus::Json;

namespace {

constexpr std::size_t kMaxWords = 80;
constexpr double kMaxWeight = 100;
constexpr double kBonusPerCloud = 8;		//ほかのクラウドにも出てくる語に足す重み

struct Combined {
	Json word;				//最初に出てきた書き方
	double weight = 0;
	double sources = 0;
	bool is_kept = false;
	int clouds = 0;
	std::string reason;		//除いた理由。最初に書いてあったもの

	[[nodiscard]] double final_weight() const { return std::min(kMaxWeight, std::floor(weight + (clouds - 1) * kBonusPerCloud + 0.5)); }
};

//Number(value) || fallback
double number_or(const Json& value, double fallback) {
	const double number = js::to_number(value);
	return std::isnan(number) || number == 0 ? fallback : number;
}

//出てきた順
std::vector<Combined> combine(const std::vector<Json>& clouds) {
	std::vector<Combined> words;
	std::unordered_map<std::string, std::size_t> positions;
	for (const Json& cloud : clouds) {
		for (const Json& item : cloud.at("result").at("words").items()) {
			const Json& word = item.at("word");
			const std::string key(portus::ecma_trim(word.is_null() ? "" : js::to_lower_case(js::to_string(word))));
			if (key.empty()) continue;
			const auto [found, added] = positions.try_emplace(key, words.size());
			if (added) words.push_back({ .word = word, .reason = {} });
			Combined& combined = words[found->second];
			const bool is_kept = js::truthy(item.at("kept"));
			combined.weight += number_or(item.at("weight"), 0);
			combined.sources += number_or(item.at("sources"), 1);
			combined.is_kept = combined.is_kept || is_kept;
			combined.clouds += 1;
			if (!is_kept && combined.reason.empty()) combined.reason = item.at("reason").as_string();
		}
	}
	return words;
}

std::string summary_of(const std::vector<Json>& clouds, std::size_t word_count) {
	const std::string words = std::to_string(word_count);
	if (clouds.size() != 2) return std::to_string(clouds.size()) + " 件の関連クラウドを統合 (" + words + " 語)";
	return "「" + clouds[0].at("label").as_string() + "」 + 「" + clouds[1].at("label").as_string() + "」 の合体クラウド (" + words + " 語)";
}

}

Json merged_result(const std::vector<Json>& clouds) {
	std::vector<Combined> combined = combine(clouds);
	std::ranges::stable_sort(combined, std::greater<>(), &Combined::final_weight);
	Json words = Json::array();
	for (std::size_t i = 0; i < std::min(combined.size(), kMaxWords); ++i) {
		const Combined& word = combined[i];
		words.push_back(Json::object({
			{ "word", word.word }, { "weight", word.final_weight() }, { "sources", word.sources }, { "kept", word.is_kept }, { "reason", word.is_kept ? "" : word.reason },
		}));
	}
	Json parts = Json::array();
	std::string base_summary;
	for (const Json& cloud : clouds) {
		parts.push_back(Json::object({ { "id", cloud.at("id") }, { "label", cloud.at("label") } }));
		if (base_summary.empty()) base_summary = cloud.at("result").at("summary").as_string();
	}
	return Json::object({
		{ "summary", summary_of(clouds, combined.size()) }, { "words", std::move(words) }, { "merged_from", std::move(parts) }, { "base_summary", std::move(base_summary) },
	});
}

}
