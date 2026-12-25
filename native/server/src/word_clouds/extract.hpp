// Domain: word-clouds
#pragma once
//文書の束から、重みの付いたキーワードの一覧 (ワードクラウド) を LLM に作らせる (server/wordcloud.ts)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::word_clouds {

//{ summary, words: [{ word, weight, sources, kept, reason }] }。kept が偽の語は、束の内容と関係が薄い
[[nodiscard]] portus::Json extract(llm::Runner& llm, const std::string& label, const std::string& docs, const runtime::StopFlag& stop);

//{ related, reason }。返事が JSON でなければ nullopt
[[nodiscard]] std::optional<portus::Json> check_relevance(llm::Runner& llm, const std::string& word, const std::string& context, const runtime::StopFlag& stop);

}
