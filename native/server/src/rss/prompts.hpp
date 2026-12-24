// Domain: feed-ingestion
#pragma once
//LLM に頼む文と、返事の読み方 (server/rss の score.ts・summarize.ts・digest.ts)
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "rss/interests.hpp"

namespace memoria::server::rss {

struct Judgement {
	double score = 0;		//0〜1
	std::optional<std::string> matched;		//いちばん合った興味テーマの名前
	std::string reason;
};

//article は rss_articles の行
[[nodiscard]] std::string score_prompt(const portus::Json& article, const std::vector<Interest>& interests);
//点が読めなければ nullopt
[[nodiscard]] std::optional<Judgement> read_judgement(std::string_view reply);

//page_html は記事のページ。取れなかったら空にする (フィードに書かれた概要から作る)
[[nodiscard]] std::string summary_prompt(const portus::Json& article, std::string_view page_html);
//空なら、要約が得られなかった
[[nodiscard]] std::string read_summary(std::string_view reply);

[[nodiscard]] std::string digest_prompt(const portus::Json& articles, const std::vector<Interest>& interests);
[[nodiscard]] std::string read_digest(std::string_view reply);

}
