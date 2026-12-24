// Domain: daily-briefing
#include "recommendations/materials.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include <portus/util.hpp>

#include "db/day_window.hpp"
#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"

namespace memoria::server::recommendations {

using portus::Json;

namespace {

constexpr int kMaxDomains = 30;
constexpr int kMaxBookmarks = 40;
constexpr int kMaxActivities = 80;
constexpr int kMaxGames = 20;
constexpr int kMaxApps = 25;
constexpr int kMaxDigs = 20;
constexpr int kMaxNews = 30;
constexpr int kMaxAiArticles = 20;
constexpr std::int64_t kNewsWindowMs = 72LL * 60 * 60 * 1000;
constexpr std::size_t kAppTitles = 3;
//LLM に見せるときの長さ (UTF-16 の単位)
constexpr std::size_t kTextUnits = 200;
constexpr std::size_t kMemoUnits = 80;
constexpr std::size_t kPromptUnits = 300;
constexpr std::size_t kDigResultUnits = 400;
constexpr std::size_t kDigShownUnits = 300;
constexpr std::size_t kDateUnits = 10;

std::string window() {
	return db::days_ago(kMaterialDays);
}

//`${value}`
std::string shown(const Json& value) {
	return js::to_string(value);
}

//value ?? '?'
std::string or_unknown(const Json& value) {
	return value.is_null() ? "?" : shown(value);
}

//a || b
const std::string& either(const Json& a, const Json& b) {
	return a.as_string().empty() ? b.as_string() : a.as_string();
}

std::string joined(const Json::Array& items, const char* separator) {
	std::string out;
	for (std::size_t i = 0; i < items.size(); ++i) out += (i == 0 ? "" : separator) + shown(items[i]);
	return out;
}

//1 件 1 段落にして改行で繋ぐ
template <class Show>
std::string lines(const Json& rows, Show show) {
	std::string out;
	for (const Json& row : rows.items()) out += (out.empty() ? "" : "\n") + show(row);
	return out;
}

Json first_column(const Json& rows, const char* column) {
	Json out = Json::array();
	for (const Json& row : rows.items()) out.push_back(row.at(column));
	return out;
}

}

Json visited_domains(db::Database& db) {
	const Json rows = db::select_all(db, R"sql(
		SELECT domain, COUNT(*) AS visits, MAX(visited_at) AS last_seen_at
		FROM visit_events
		WHERE visited_at >= datetime('now', ?) AND domain IS NOT NULL AND domain <> ''
		GROUP BY domain
		ORDER BY visits DESC
		LIMIT ?)sql", { window(), kMaxDomains });
	Json out = Json::array();
	for (Json row : rows.items()) {
		const Json titles = db::select_all(db, R"sql(
			SELECT DISTINCT title FROM visit_events
			WHERE domain = ? AND visited_at >= datetime('now', ?) AND title IS NOT NULL AND title <> ''
			ORDER BY visited_at DESC
			LIMIT 3)sql", { row.at("domain"), window() });
		row.set("sample_titles", first_column(titles, "title"));
		out.push_back(std::move(row));
	}
	return out;
}

std::string show_domains(const Json& domains) {
	return lines(domains, [](const Json& domain) {
		return "- " + shown(domain.at("domain")) + "  (" + shown(domain.at("visits")) + " visits, last " + shown(domain.at("last_seen_at")) + ")  titles: "
			+ js::slice_units(joined(domain.at("sample_titles").items(), " | "), kTextUnits);
	});
}

Json recent_bookmarks(db::Database& db) {
	const Json rows = db::select_all(db, R"sql(
		SELECT id, url, title, summary, memo, created_at
		FROM bookmarks
		WHERE created_at >= datetime('now', ?)
		ORDER BY created_at DESC
		LIMIT ?)sql", { window(), kMaxBookmarks });
	Json out = Json::array();
	if (rows.items().empty()) return out;
	std::string marks;
	std::vector<Json> ids;
	for (const Json& row : rows.items()) {
		marks += marks.empty() ? "?" : ",?";
		ids.push_back(row.at("id"));
	}
	std::unordered_map<double, Json> categories;
	const Json found = db::select_all(db, ("SELECT bookmark_id, category FROM bookmark_categories WHERE bookmark_id IN (" + marks + ")").c_str(), ids);
	for (const Json& row : found.items()) categories[row.at("bookmark_id").as_number()].push_back(row.at("category"));
	for (Json row : rows.items()) {
		row.set("categories", categories[row.at("id").as_number()]);
		out.push_back(std::move(row));
	}
	return out;
}

std::string show_bookmarks(const Json& bookmarks) {
	return lines(bookmarks, [](const Json& bookmark) {
		const Json::Array& categories = bookmark.at("categories").items();
		const std::string& memo = bookmark.at("memo").as_string();
		return "- " + shown(bookmark.at("created_at")) + (categories.empty() ? "" : " [" + joined(categories, ",") + "]") + " " + shown(bookmark.at("title"))
			+ "\n  " + shown(bookmark.at("url")) + "\n  " + js::slice_units(bookmark.at("summary").as_string(), kTextUnits)
			+ (memo.empty() ? "" : " memo=" + js::slice_units(memo, kMemoUnits));
	});
}

Json recent_activity(db::Database& db, std::string_view kind) {
	return db::select_all(db, R"sql(
		SELECT occurred_at, source, content
		FROM activity_events
		WHERE kind = ? AND occurred_at >= datetime('now', ?)
		ORDER BY occurred_at DESC
		LIMIT ?)sql", { kind, window(), kMaxActivities });
}

std::string show_commits(const Json& commits) {
	return lines(commits, [](const Json& commit) {
		const std::string& message = commit.at("content").as_string();
		return "- " + shown(commit.at("occurred_at")) + " [" + or_unknown(commit.at("source")) + "] " + js::slice_units(message.substr(0, message.find('\n')), kTextUnits);
	});
}

std::string show_prompts(const Json& prompts) {
	return lines(prompts, [](const Json& prompt) {
		return "- " + shown(prompt.at("occurred_at")) + " [" + or_unknown(prompt.at("source")) + "] "
			+ js::single_spaced(js::slice_units(prompt.at("content").as_string(), kPromptUnits));
	});
}

Json played_games(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT appid, name, MAX(playtime_2weeks_min) - MIN(playtime_2weeks_min) AS minutes_7d, MAX(sampled_at) AS last_played_at
		FROM steam_activity
		WHERE sampled_at >= datetime('now', ?)
		GROUP BY appid, name
		HAVING minutes_7d > 0
		ORDER BY minutes_7d DESC
		LIMIT ?)sql", { window(), kMaxGames });
}

std::string show_games(const Json& games) {
	if (games.items().empty()) return "ゲーム: (ログなし)";
	return "ゲーム:\n" + lines(games, [](const Json& game) {
		return "- " + shown(game.at("name")) + " (appid=" + shown(game.at("appid")) + ")  " + shown(game.at("minutes_7d")) + " min in last 7d, last=" + shown(game.at("last_played_at"));
	});
}

Json used_apps(db::Database& db) {
	//1 行が sample_interval_sec 秒ぶん
	const Json rows = db::select_all(db, R"sql(
		SELECT s.process_name, a.name AS app_name, a.kind AS kind, SUM(s.sample_interval_sec) / 60.0 AS minutes_7d
		FROM app_samples s
		LEFT JOIN applications a ON a.process_name = s.process_name
		WHERE s.sampled_at >= datetime('now', ?)
		GROUP BY s.process_name
		HAVING minutes_7d >= 5
		ORDER BY minutes_7d DESC
		LIMIT ?)sql", { window(), kMaxApps });
	Json out = Json::array();
	for (Json row : rows.items()) {
		const Json titles = db::select_all(db, R"sql(
			SELECT DISTINCT window_title FROM app_samples
			WHERE process_name = ? AND sampled_at >= datetime('now', ?) AND window_title IS NOT NULL AND window_title <> ''
			ORDER BY sampled_at DESC
			LIMIT 5)sql", { row.at("process_name"), window() });
		row.set("minutes_7d", std::floor(row.at("minutes_7d").as_number() + 0.5));
		row.set("sample_titles", first_column(titles, "window_title"));
		out.push_back(std::move(row));
	}
	return out;
}

std::string show_apps(const Json& apps) {
	if (apps.items().empty()) return "アプリ: (ログなし)";
	return "アプリ:\n" + lines(apps, [](const Json& app) {
		const Json& name = app.at("app_name").is_null() ? app.at("process_name") : app.at("app_name");
		Json::Array titles = app.at("sample_titles").items();
		if (titles.size() > kAppTitles) titles.resize(kAppTitles);
		return "- " + shown(name) + " [" + or_unknown(app.at("kind")) + "]  " + shown(app.at("minutes_7d")) + " min  titles: " + js::slice_units(joined(titles, " | "), kTextUnits);
	});
}

Json recent_digs(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT query, created_at, status, result_json
		FROM dig_sessions
		WHERE created_at >= datetime('now', ?)
		ORDER BY created_at DESC
		LIMIT ?)sql", { window(), kMaxDigs });
}

std::string show_digs(const Json& digs) {
	if (digs.items().empty()) return "Dig: (なし)";
	return "Dig (深掘り検索):\n" + lines(digs, [](const Json& dig) {
		const std::string preview = js::single_spaced(js::slice_units(dig.at("result_json").as_string(), kDigResultUnits));
		return "- " + shown(dig.at("created_at")) + " [" + shown(dig.at("status")) + "] " + shown(dig.at("query")) + "\n  " + js::slice_units(preview, kDigShownUnits);
	});
}

Json top_news(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT a.title, a.url, a.published_at, a.fetched_at, a.ai_summary, a.summary, f.title AS feed_title
		FROM rss_articles a
		JOIN rss_feeds f ON f.id = a.feed_id
		WHERE COALESCE(a.published_at, a.fetched_at) >= ?
		ORDER BY (a.ai_score IS NULL), a.ai_score DESC, a.published_at DESC
		LIMIT ?)sql", { portus::iso_time(portus::now_ms() - kNewsWindowMs), kMaxNews });
}

std::string show_news(const Json& news) {
	if (news.items().empty()) return "ニュース: (記事なし)";
	return lines(news, [](const Json& article) {
		const std::string& feed = article.at("feed_title").as_string();
		const Json& when = article.at("published_at").is_null() ? article.at("fetched_at") : article.at("published_at");
		return "- " + js::slice_units(when.as_string(), kDateUnits) + (feed.empty() ? "" : " [" + feed + "]") + " " + shown(article.at("title"))
			+ "\n  " + shown(article.at("url")) + "\n  " + js::slice_units(js::single_spaced(either(article.at("ai_summary"), article.at("summary"))), kTextUnits);
	});
}

Json ai_articles(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT title, body_md, for_date, tags, created_at
		FROM ai_articles
		ORDER BY COALESCE(for_date, substr(created_at,1,10)) DESC, created_at DESC
		LIMIT ?)sql", { kMaxAiArticles });
}

std::string show_ai_articles(const Json& articles) {
	if (articles.items().empty()) return "AI 記事: (なし)";
	return lines(articles, [](const Json& article) {
		std::string tags;
		const Json saved_tags = db::parsed_or_null(article.at("tags"));
		for (const Json& tag : saved_tags.items()) {
			const std::string value = js::trimmed(js::string_only(tag.at("value")).value_or(""));
			if (!value.empty() && !js::trimmed(js::string_only(tag.at("category")).value_or("")).empty()) tags += (tags.empty() ? "" : ",") + value;
		}
		const Json& when = article.at("for_date").is_null() ? article.at("created_at") : article.at("for_date");
		return "- " + js::slice_units(when.as_string(), kDateUnits) + (tags.empty() ? "" : " [" + tags + "]") + " " + shown(article.at("title"))
			+ "\n  " + js::slice_units(js::single_spaced(article.at("body_md").as_string()), kTextUnits);
	});
}

Json enabled_interests(db::Database& db) {
	return db::select_all(db, "SELECT label FROM rss_interests WHERE enabled = 1 ORDER BY id");
}

}
