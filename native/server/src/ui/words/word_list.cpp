// Domain: web-frontend
#include "ui/words/word_list.hpp"

#include <algorithm>
#include <string>

#include "js/coerce.hpp"
#include "js/lower_case.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;

namespace {

constexpr int kSizes = 10;		//parts.css の .word.s0〜.s9

std::string hint(const Json& item, bool is_kept) {
	if (is_kept) return "重み " + plain(item.at("weight")) + "、出どころ " + plain(item.at("sources")) + " 件";
	const std::string& reason = item.at("reason").as_string();
	return "関係が薄い: " + (reason.empty() ? "(理由なし)" : reason);
}

}

std::set<std::string> hidden_words(const Visit& visit) {
	std::set<std::string> out;
	const Json hidden = visit.get("/api/stopwords");
	for (const Json& item : hidden.at("items").items()) out.insert(js::to_lower_case(item.at("word").as_string()));
	return out;
}

std::string word_address(std::string_view word, const WordPlace& place) {
	return address("/ui/words", { { "word", word }, { "source", place.source }, { "dig", place.dig_screen }, { "cloud", place.cloud } });
}

Html word_list(const Visit& visit, const Json& words, std::string_view source) {
	return word_list(visit, words, WordPlace{ .source = std::string(source), .dig_screen = {}, .cloud = {} });
}

Html word_list(const Visit& visit, const Json& words, const WordPlace& place) {
	const std::set<std::string> hidden = hidden_words(visit);
	double heaviest = 1;
	for (const Json& item : words.items()) heaviest = std::max(heaviest, item.at("weight").as_number(1));

	Html out;
	for (const Json& item : words.items()) {
		const std::string& word = item.at("word").as_string();
		if (word.empty() || hidden.contains(js::to_lower_case(word))) continue;
		const bool is_kept = js::truthy(item.at("kept"));
		const int size = std::clamp(static_cast<int>(item.at("weight").as_number(1) / heaviest * kSizes), 0, kSizes - 1);
		out += html(R"(<a class="word s{} {}" href="{}" data-part="popup" title="{}">{}</a> )",
			size, is_kept ? "" : "dropped", Link(word_address(word, place)), hint(item, is_kept), word);
	}
	return out.empty() ? empty_note("該当する語はありません") : html(R"(<div class="words">{}</div>)", out);
}

}
