// Domain: ai-hub
#pragma once
//自動で書いた記事の行 (ai_articles)。返す行の source_refs と tags は、JSON を読んだ配列
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::ai_hub {

struct NewArticle {
	std::string title;
	std::string body;
	std::optional<std::string> topic_key;			//同じ話題を 2 度書かないための鍵
	portus::Json source_refs = portus::Json::array();
	const char* origin = "digest";					//"digest" (毎朝の自動) か "requested" (頼まれたもの)
	std::optional<std::string> for_date;
	portus::Json tags = portus::Json::array();
};
std::int64_t add_article(db::Database& db, const NewArticle& article);

//無ければ null
[[nodiscard]] portus::Json find_article(db::Database& db, double id);
[[nodiscard]] std::optional<std::int64_t> find_by_topic(db::Database& db, const std::string& topic_key);

struct ArticleFilter {
	double limit = 50;
	std::optional<std::string> from;		//作業日の範囲
	std::optional<std::string> to;
	portus::Json tags = portus::Json::array();		//全部付いているものだけ
};
//作業日の新しい順
[[nodiscard]] portus::Json list_articles(db::Database& db, const ArticleFilter& filter);
//プロジェクトのほかのタグが 1 つも無い記事
[[nodiscard]] portus::Json list_without_suggested_tags(db::Database& db);

//タグごとの記事の数 [{ category, value, count }]。多い順
[[nodiscard]] portus::Json count_tags(db::Database& db);
[[nodiscard]] double count_articles(db::Database& db);
//日記のある日と、その日の記事の数 [{ date, articleCount }]。新しい順
[[nodiscard]] portus::Json days_with_diary(db::Database& db, const std::string& from, const std::string& to);

void set_note(db::Database& db, double id, const std::string& note_id);
void set_tags(db::Database& db, double id, const portus::Json& tags);
void set_text(db::Database& db, double id, const std::string& title, const std::string& body);

}
