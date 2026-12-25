// Domain: word-clouds
#include "word_clouds/extract.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <stdexcept>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "llm/reply_json.hpp"

namespace memoria::server::word_clouds {

using portus::Json;

namespace {

constexpr int kExtractTimeoutMs = 300'000;
constexpr int kCheckTimeoutMs = 60'000;
constexpr std::size_t kShownReplyUnits = 400;
constexpr double kMaxWeight = 100;

std::string extract_prompt(const std::string& label, const std::string& docs) {
	return R"text(You are extracting a word cloud from the provided documents.

Return STRICTLY one JSON object and nothing else (no prose, no code fences):

{
  "summary": "1〜2 文で対象領域を要約 (日本語)",
  "words": [
    {
      "word": "...",                    // 単語または短いフレーズ
      "weight": 1〜100,                  // 出現/重要度スコア。複数の文書で繰り返し出る語は高く
      "sources": 1以上,                  // この語が出現した文書数
      "kept": true|false,               // summary と関係が薄ければ false
      "reason": ""                      // kept=false の理由 (任意)
    }
  ]
}

- words は 25〜60 語まで返す。
- 文書間で重複する語を優先し、重複度が高いほど weight を大きくする。
- ストップワード、汎用語 (例: "the", "こと", "もの")、サイト名・著者名・年号単独は除外。
- summary に直接関係しない語は kept=false にして reason を一言。
- 言語は文書の主要言語に合わせる (日英混在なら原文の語をそのまま)。

LABEL: )text" + label + "\n\nDOCUMENTS:\n" + docs;
}

std::string relevance_prompt(const std::string& word, const std::string& context) {
	return "Decide whether the WORD is meaningfully related to the CONTEXT.\n"
		"Return STRICTLY one JSON object and nothing else: {\"related\": true|false, \"reason\": \"<短い理由>\"}.\n"
		"\n"
		"WORD: " + word + "\n"
		"CONTEXT: " + context;
}

//1〜100 の整数。数でなければ 1
double weight_of(const Json& value) {
	const double weight = js::to_number(value);
	return std::isfinite(weight) ? std::clamp(std::floor(weight + 0.5), 1.0, kMaxWeight) : 1;
}

double source_count(const Json& value) {
	const double count = js::to_number(value);
	return std::isnan(count) ? 1 : std::max(1.0, std::floor(count));
}

}

Json extract(llm::Runner& llm, const std::string& label, const std::string& docs, const runtime::StopFlag& stop) {
	if (portus::ecma_trim(docs).empty()) throw std::runtime_error("no documents to extract from");
	const std::string reply = llm.run({ .task = llm::Task::cloud_extract, .prompt = extract_prompt(label, docs), .tools = {}, .timeout_ms = kExtractTimeoutMs, .stop = stop });
	Json parsed;
	try {
		parsed = llm::parse_fenced(reply);
	} catch (const std::exception& error) {
		throw std::runtime_error(std::string("Failed to parse claude output as JSON: ") + error.what() + "\nRaw: " + js::slice_units(reply, kShownReplyUnits));
	}
	if (!js::property(parsed, "words").is_array()) throw std::runtime_error("claude output missing words[]");
	Json words = Json::array();
	for (const Json& item : parsed.at("words").items()) {
		std::string word = js::trimmed(js::property(item, "word"));
		if (word.empty()) continue;
		words.push_back(Json::object({
			{ "word", std::move(word) }, { "weight", weight_of(item.at("weight")) }, { "sources", source_count(item.at("sources")) },
			{ "kept", item.at("kept") != Json(false) }, { "reason", js::trimmed(item.at("reason")) },
		}));
	}
	return Json::object({ { "summary", js::trimmed(parsed.at("summary")) }, { "words", std::move(words) } });
}

std::optional<Json> check_relevance(llm::Runner& llm, const std::string& word, const std::string& context, const runtime::StopFlag& stop) {
	const std::string reply = llm.run({ .task = llm::Task::cloud_validate, .prompt = relevance_prompt(word, context), .tools = {}, .timeout_ms = kCheckTimeoutMs, .stop = stop });
	Json parsed;
	try {
		parsed = llm::parse_fenced(reply);
	} catch (const std::exception&) {
		return std::nullopt;
	}
	return Json::object({ { "related", js::truthy(js::property(parsed, "related")) }, { "reason", js::trimmed(parsed.at("reason")) } });
}

}
