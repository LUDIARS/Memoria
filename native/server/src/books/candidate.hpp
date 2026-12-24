// Domain: books
#pragma once
//書誌の相手から届いた本 1 冊。どの相手のものも、この形にそろえる
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::books {

struct Candidate {
	std::optional<std::string> isbn13;
	std::string title;
	std::vector<std::string> authors;
	std::optional<std::string> publisher;
	std::optional<std::string> series;
	std::optional<std::string> published_on;
	std::optional<std::string> cover_url;
	std::optional<std::string> url;
	std::string source;							//"google_books"・"openbd"・"ndl"・"rakuten"・"llm_inferred"
	std::optional<double> rating;				//平均の評価 (0〜5)
	std::optional<double> rating_count;
	std::optional<double> sales_rank;			//楽天の売れ筋の順位 (1 から)
};

[[nodiscard]] portus::Json to_json(const Candidate& candidate);

//無ければ null
template <class T>
[[nodiscard]] portus::Json json_or_null(const std::optional<T>& value) {
	return value ? portus::Json(*value) : portus::Json();
}
[[nodiscard]] portus::Json json_list(const std::vector<std::string>& texts);

}
