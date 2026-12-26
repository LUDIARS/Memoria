// Domain: ai-hub
#include "ai_hub/knowledge_import.hpp"

#include <algorithm>
#include <utility>

#include <portus/text.hpp>

#include "ai_hub/articles.hpp"
#include "ai_hub/tags.hpp"
#include "net/web_url.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

bool is_publication_key(std::string_view key) {
	constexpr std::string_view kShape = "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx";
	return std::ranges::equal(key, kShape, [](char one, char shape) {
		if (shape == 'x') return (one >= '0' && one <= '9') || (one >= 'a' && one <= 'f');
		if (shape == 'y') return one == '8' || one == '9' || one == 'a' || one == 'b';
		return one == shape;
	});
}

std::optional<KnowledgeArticle> read_knowledge_article(const Json& body) {
	KnowledgeArticle out{ body.at("title").as_string(), body.at("body_md").as_string(), body.at("source_url").as_string() };
	for (const std::string* text : { &out.title, &out.body, &out.source_url }) {
		if (portus::ecma_trim(*text).empty()) return std::nullopt;
	}
	const std::optional<net::WebUrl> source = net::parse_web_url(out.source_url);
	return source && net::is_http(*source) ? std::optional(std::move(out)) : std::nullopt;
}

ImportedArticle import_knowledge(db::Database& db, const std::string& key, const KnowledgeArticle& article) {
	const std::string topic = "concordia:knowledge:" + key;
	lapilli::sqlite::Transaction transaction(db);
	if (const std::optional<std::int64_t> id = find_by_topic(db, topic)) return { *id, false };
	const std::int64_t id = add_article(db, {
		.title = article.title, .body = article.body, .topic_key = topic,
		.source_refs = Json::array({ Json::object({ { "kind", "knowledge_article" }, { "ref", article.source_url } }) }),
		.origin = "requested", .for_date = std::nullopt, .tags = Json::array({ make_tag("内容タイプ", "ナレッジ") }),
	});
	transaction.commit();
	return { id, true };
}

}
