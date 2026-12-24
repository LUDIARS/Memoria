// Domain: ai-hub
#include "ai_hub/articles.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ai_hub/tags.hpp"
#include "db/json_row.hpp"
#include "db/parsed_column.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

constexpr double kMaxListed = 500;
constexpr double kDefaultListed = 50;

#define MEMORIA_ARTICLE_COLUMNS "SELECT id, title, body_md, topic_key, source_refs, origin, for_date, tags, note_id, created_at FROM ai_articles "

Json parsed_list(const Json& column) {
	Json list = db::parsed_or_null(column);
	return list.is_array() ? list : Json::array();
}

Json with_lists(Json row) {
	row.set("source_refs", parsed_list(row.at("source_refs")));
	row.set("tags", stored_tags(db::parsed_or_null(row.at("tags"))));
	return row;
}

Json all_with_lists(const Json& rows) {
	Json out = Json::array();
	for (const Json& row : rows.items()) out.push_back(with_lists(row));
	return out;
}

//空の並びは null にする
Json list_column(const Json& list) {
	return list.items().empty() ? Json() : Json(list.dump());
}

Json text_or_null(const std::optional<std::string>& text) {
	return text ? Json(*text) : Json();
}

bool has_all_tags(const Json& article, const Json& tags) {
	const auto& own = article.at("tags").items();
	return std::ranges::all_of(tags.items(), [&](const Json& tag) { return std::ranges::find(own, tag) != own.end(); });
}

//Math.max(1, Math.min(500, Number(limit) || 50))
double safe_limit(double limit) {
	return std::isnan(limit) || limit == 0 ? kDefaultListed : std::clamp(limit, 1.0, kMaxListed);
}

}

std::int64_t add_article(db::Database& db, const NewArticle& article) {
	return db::execute(db, "INSERT INTO ai_articles (title, body_md, topic_key, source_refs, origin, for_date, tags) VALUES (?, ?, ?, ?, ?, ?, ?)", {
		article.title, article.body, text_or_null(article.topic_key), list_column(article.source_refs), article.origin, text_or_null(article.for_date), list_column(article.tags),
	}).last_insert_rowid;
}

Json find_article(db::Database& db, double id) {
	Json row = db::select_one(db, MEMORIA_ARTICLE_COLUMNS "WHERE id = ?", { id });
	return row.is_null() ? row : with_lists(std::move(row));
}

std::optional<std::int64_t> find_by_topic(db::Database& db, const std::string& topic_key) {
	auto statement = db.prepare("SELECT id FROM ai_articles WHERE topic_key = ?");
	statement.bind(1, topic_key);
	return statement.first([](const auto& row) { return row.column_int64(0); });
}

Json list_articles(db::Database& db, const ArticleFilter& filter) {
	const double limit = safe_limit(filter.limit);
	const bool is_by_tag = !filter.tags.items().empty();
	std::string where;
	std::vector<Json> values;
	const auto add_condition = [&](const char* condition, const std::optional<std::string>& value) {
		if (!value) return;
		where += (where.empty() ? "WHERE " : " AND ") + std::string(condition);
		values.emplace_back(*value);
	};
	add_condition("for_date >= ?", filter.from);
	add_condition("for_date <= ?", filter.to);
	//タグは JSON の列なので、広めに読んでから絞る
	values.emplace_back(is_by_tag ? kMaxListed : limit);
	const std::string sql = MEMORIA_ARTICLE_COLUMNS + where + " ORDER BY COALESCE(for_date, substr(created_at,1,10)) DESC, created_at DESC LIMIT ?";
	const Json articles = all_with_lists(db::select_all(db, sql.c_str(), values));
	if (!is_by_tag) return articles;
	Json out = Json::array();
	for (const Json& article : articles.items()) {
		if (static_cast<double>(out.items().size()) >= std::trunc(limit)) break;
		if (has_all_tags(article, filter.tags)) out.push_back(article);
	}
	return out;
}

Json list_without_suggested_tags(db::Database& db) {
	Json out = Json::array();
	const Json articles = all_with_lists(db::select_all(db, MEMORIA_ARTICLE_COLUMNS "ORDER BY created_at DESC LIMIT ?", { kMaxListed }));
	for (const Json& article : articles.items()) {
		const bool has_suggested = std::ranges::any_of(article.at("tags").items(), [](const Json& tag) { return tag.at("category").as_string() != kProjectCategory; });
		if (!has_suggested) out.push_back(article);
	}
	return out;
}

Json count_tags(db::Database& db) {
	std::vector<std::pair<Json, int>> counts;		//初めて見た順
	std::unordered_map<std::string, std::size_t> places;
	const Json rows = db::select_all(db, "SELECT tags FROM ai_articles WHERE tags IS NOT NULL");
	for (const Json& row : rows.items()) {
		const Json tags = stored_tags(db::parsed_or_null(row.at("tags")));
		for (const Json& tag : tags.items()) {
			const auto [place, is_new] = places.emplace(tag_key(tag), counts.size());
			if (is_new) counts.emplace_back(tag, 0);
			++counts[place->second].second;
		}
	}
	std::ranges::stable_sort(counts, std::greater{}, &std::pair<Json, int>::second);
	Json out = Json::array();
	for (auto& [tag, count] : counts) {
		tag.set("count", count);
		out.push_back(std::move(tag));
	}
	return out;
}

double count_articles(db::Database& db) {
	return db::select_one(db, "SELECT COUNT(*) AS c FROM ai_articles").at("c").as_number();
}

Json days_with_diary(db::Database& db, const std::string& from, const std::string& to) {
	std::map<std::string, Json, std::less<>> counts;
	const Json totals = db::select_all(db, "SELECT for_date AS d, COUNT(*) AS c FROM ai_articles WHERE for_date >= ? AND for_date <= ? GROUP BY for_date", { from, to });
	for (const Json& row : totals.items()) {
		counts.emplace(row.at("d").as_string(), row.at("c"));
	}
	Json out = Json::array();
	const Json days = db::select_all(db, "SELECT date FROM diary_entries WHERE date >= ? AND date <= ? ORDER BY date DESC", { from, to });
	for (const Json& row : days.items()) {
		const auto count = counts.find(row.at("date").as_string());
		out.push_back(Json::object({ { "date", row.at("date") }, { "articleCount", count == counts.end() ? Json(0) : count->second } }));
	}
	return out;
}

void set_note(db::Database& db, double id, const std::string& note_id) {
	db::execute(db, "UPDATE ai_articles SET note_id = ? WHERE id = ?", { note_id, id });
}

void set_tags(db::Database& db, double id, const Json& tags) {
	db::execute(db, "UPDATE ai_articles SET tags = ? WHERE id = ?", { list_column(tags), id });
}

void set_text(db::Database& db, double id, const std::string& title, const std::string& body) {
	db::execute(db, "UPDATE ai_articles SET title = ?, body_md = ? WHERE id = ?", { title, body, id });
}

#undef MEMORIA_ARTICLE_COLUMNS

}
