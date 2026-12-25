// Domain: concordia-integration
#pragma once
//見張っているリポを、GitHub から取り直して控える
#include <cstddef>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "github/api_client.hpp"
#include "repo_watch/github_summary.hpp"
#include "repo_watch/repo_input.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::repo_watch {

//同時に進める数を数える組と、その中の対象
inline constexpr const char* kLane = "repo-watch";
inline constexpr const char* kAllLane = "repo-watch-all";
inline constexpr const char* kAllTarget = "all";

[[nodiscard]] bool is_on_github(const portus::Json& row);
[[nodiscard]] std::string slug_of(const portus::Json& row);
[[nodiscard]] std::string unsupported(const portus::Json& row);
//画面に出す形 (RepoCard)
[[nodiscard]] portus::Json card(db::Database& db, portus::Json row);

//Thread-safety: thread-safe。写しを作って、裏の仕事に持たせてよい
class Refresher {
public:
	Refresher(db::SharedDatabase& database, chains::Ledger& chains, EnvLookup env) : database_(&database), chains_(&chains), env_(std::move(env)) {}

	[[nodiscard]] std::string token() const;		//無ければ空
	[[nodiscard]] github::ApiClient client(runtime::StopFlag stop) const;

	//今の口。終わるまで待つ。GitHub の失敗は、控えの fetch_error に入る
	[[nodiscard]] portus::Json refresh(const portus::Json& row) const;
	void refresh_all() const;

	//チェーンで始める。裏で動かす
	void start_add(const Repo& repo, const chains::WorkPtr& work) const;
	void start_refresh(const portus::Json& row, const chains::WorkPtr& work) const;
	void start_refresh_all(const chains::WorkPtr& work) const;

private:
	struct Refreshed {
		portus::Json card;
		Summary summary;
	};

	//取り直して控えを書き換える。GitHub の失敗は例外にしない
	[[nodiscard]] Refreshed refresh_row(const portus::Json& row, chains::Step& step) const;
	//rows を at_once 件ずつ取り直す。1 件の失敗では止めない
	[[nodiscard]] portus::Json refresh_rows(const portus::Json& rows, std::size_t at_once, chains::Step& step) const;

	db::SharedDatabase* database_;
	chains::Ledger* chains_;
	EnvLookup env_;
};

}
