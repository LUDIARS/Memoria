// Domain: ai-hub
#pragma once
//LLM に頼んで、1 つの話題を記事にし、タグを付ける (server/ai-hub/generator.ts)。どれも返事が来るまで戻らない
#include <string>
#include <utility>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "llm/runner.hpp"

namespace memoria::server::ai_hub {

//記事にする話題
struct Topic {
	std::string title;
	std::string summary;		//なぜ記事になるか
	std::string angle;			//どう書くか
	std::string key;			//同じ話題を 2 度書かないための鍵
	portus::Json source_refs = portus::Json::array();		//元になった作業 [{ kind, ref, repo }]
};

struct WrittenArticle {
	std::string title;
	std::string body;
	portus::Json tags;
};

class Writer {
public:
	Writer(llm::Runner& llm, portus::Logger log) : llm_(llm), log_(std::move(log)) {}

	//LLM の失敗は例外のまま。タグだけが付けられなければ、リポジトリの名前のタグだけになる
	[[nodiscard]] WrittenArticle write(const Topic& topic) const;
	//書き終えた記事からタグを選ばせる。失敗したら空
	[[nodiscard]] portus::Json suggest_tags(const std::string& title, const std::string& body) const;

private:
	llm::Runner& llm_;
	portus::Logger log_;
};

}
