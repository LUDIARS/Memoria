// Domain: dev-throughput
#include "dev_throughput/store.hpp"

#include "db/json_row.hpp"

namespace memoria::server::dev_throughput {

using portus::Json;

namespace {

//数でない項目は落とす。読めなければ空
Json read_by_repo(const std::string& stored) {
	Json counts = Json::object();
	try {
		const Json parsed = Json::parse(stored);
		for (const auto& [repo, count] : parsed.members()) {
			if (count.is_number()) counts.set(repo, count);
		}
	} catch (const portus::JsonError&) {
		return Json::object();
	}
	return counts;
}

}

std::vector<Day> list_days(db::Database& db, const std::vector<std::string>& days) {
	std::vector<Day> out;
	for (const std::string& day : days) {
		const Json row = db::select_one(db, "SELECT * FROM dev_throughput_daily WHERE day = ?", { day });
		if (row.is_null()) out.push_back({ day, {}, Json::object(), {}, {} });
		else out.push_back({ day, row.at("rv_merged"), read_by_repo(row.at("rv_by_repo").as_string()), row.at("commits"), row.at("code_additions") });
	}
	return out;
}

void save_merges(db::Database& db, const std::string& day, const MergeCount& count, const std::string& at) {
	db::execute(db, "INSERT INTO dev_throughput_daily (day, rv_merged, rv_by_repo, collected_at) VALUES (?, ?, ?, ?)"
		" ON CONFLICT(day) DO UPDATE SET rv_merged = excluded.rv_merged, rv_by_repo = excluded.rv_by_repo, collected_at = excluded.collected_at",
		{ day, count.total, count.by_repo.dump(), at });
}

void save_commits(db::Database& db, const std::string& day, double commits, const std::string& at) {
	db::execute(db, "INSERT INTO dev_throughput_daily (day, commits, collected_at) VALUES (?, ?, ?)"
		" ON CONFLICT(day) DO UPDATE SET commits = excluded.commits, collected_at = excluded.collected_at",
		{ day, commits, at });
}

void save_code_additions(db::Database& db, const std::string& day, double additions, const std::string& at) {
	db::execute(db, "INSERT INTO dev_throughput_daily (day, code_additions, collected_at) VALUES (?, ?, ?)"
		" ON CONFLICT(day) DO UPDATE SET code_additions = excluded.code_additions, collected_at = excluded.collected_at",
		{ day, additions, at });
}

std::optional<double> read_cached_additions(db::Database& db, const std::string& repo, const std::string& sha) {
	const Json row = db::select_one(db, "SELECT additions FROM dev_throughput_code_cache_v1 WHERE repo = ? AND sha = ?", { repo, sha });
	return row.is_null() ? std::nullopt : std::optional(row.at("additions").as_number());
}

void save_cached_additions(db::Database& db, const std::string& repo, const std::string& sha, double additions) {
	db::execute(db, "INSERT OR REPLACE INTO dev_throughput_code_cache_v1 (repo, sha, additions) VALUES (?, ?, ?)", { repo, sha, additions });
}

}
