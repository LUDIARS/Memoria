// Domain: dev-throughput
#pragma once
//日ごとの開発量の行。1 日 1 行で、マージ・コミット・コードの行数は別々に上書きする
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "dev_throughput/counts.hpp"

namespace memoria::server::dev_throughput {

struct Day {
	std::string day;
	portus::Json merged;			//行が無ければ null
	portus::Json merged_by_repo;	//{ "owner/name": 件数 }
	portus::Json commits;			//まだ数えていなければ null
	portus::Json code_additions;	//同じく
};

//days の順。行の無い日も入れる
[[nodiscard]] std::vector<Day> list_days(db::Database& db, const std::vector<std::string>& days);

void save_merges(db::Database& db, const std::string& day, const MergeCount& count, const std::string& at);
void save_commits(db::Database& db, const std::string& day, double commits, const std::string& at);
void save_code_additions(db::Database& db, const std::string& day, double additions, const std::string& at);

//コミットごとの、コードの追加行の控え
[[nodiscard]] std::optional<double> read_cached_additions(db::Database& db, const std::string& repo, const std::string& sha);
void save_cached_additions(db::Database& db, const std::string& repo, const std::string& sha, double additions);

}
