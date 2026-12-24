// Domain: daily-briefing
#pragma once
//おすすめの材料。いろいろな表から読む部分と、LLM に見せる文にする部分の組
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::recommendations {

inline constexpr int kMaterialDays = 7;		//直近の何日分を読むか

//よく見たドメイン。1 件ごとに、題名の例 sample_titles (3 つまで)
[[nodiscard]] portus::Json visited_domains(db::Database& db);
[[nodiscard]] std::string show_domains(const portus::Json& domains);

[[nodiscard]] portus::Json recent_bookmarks(db::Database& db);
[[nodiscard]] std::string show_bookmarks(const portus::Json& bookmarks);

//活動の記録のうち、kind のもの
[[nodiscard]] portus::Json recent_activity(db::Database& db, std::string_view kind);
[[nodiscard]] std::string show_commits(const portus::Json& commits);
[[nodiscard]] std::string show_prompts(const portus::Json& prompts);

[[nodiscard]] portus::Json played_games(db::Database& db);
[[nodiscard]] std::string show_games(const portus::Json& games);

[[nodiscard]] portus::Json used_apps(db::Database& db);
[[nodiscard]] std::string show_apps(const portus::Json& apps);

[[nodiscard]] portus::Json recent_digs(db::Database& db);
[[nodiscard]] std::string show_digs(const portus::Json& digs);

//直近 3 日のニュース。点数の高い順
[[nodiscard]] portus::Json top_news(db::Database& db);
[[nodiscard]] std::string show_news(const portus::Json& news);

//自動で書いた記事。新しい順 (日数では絞らない)
[[nodiscard]] portus::Json ai_articles(db::Database& db);
[[nodiscard]] std::string show_ai_articles(const portus::Json& articles);

//ニュースの関心テーマのうち、使っているもの
[[nodiscard]] portus::Json enabled_interests(db::Database& db);

}
