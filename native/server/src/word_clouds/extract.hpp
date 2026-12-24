// Domain: word-clouds
#pragma once
//文書の束から、重みの付いたキーワードの一覧 (ワードクラウド) を LLM に作らせる (server/wordcloud.ts)
#include <string>

#include <portus/json.hpp>

#include "llm/runner.hpp"

namespace memoria::server::word_clouds {

//{ summary, words: [{ word, weight, sources, kept, reason }] }。kept が偽の語は、束の内容と関係が薄い
[[nodiscard]] portus::Json extract(llm::Runner& llm, const std::string& label, const std::string& docs);

//{ related, reason }。返事が JSON でなければ「関係なし」とする
[[nodiscard]] portus::Json check_relevance(llm::Runner& llm, const std::string& word, const std::string& context);

}
