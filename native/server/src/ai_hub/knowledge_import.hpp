// Domain: ai-hub
#pragma once
//ほかのサービスが公開したナレッジの記事を、AI 記事に入れる。同じ鍵の記事は 1 度だけ入れ、2 度目の中身では書き換えない
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::ai_hub {

struct KnowledgeArticle {
	std::string title;
	std::string body;
	std::string source_url;
};

//小文字の UUID (版 4)
[[nodiscard]] bool is_publication_key(std::string_view key);
//title・body_md・source_url を読む。どれかが空か、source_url が http(s) でなければ nullopt
[[nodiscard]] std::optional<KnowledgeArticle> read_knowledge_article(const portus::Json& body);

struct ImportedArticle {
	std::int64_t id = 0;
	bool is_new = false;
};
[[nodiscard]] ImportedArticle import_knowledge(db::Database& db, const std::string& key, const KnowledgeArticle& article);

}
