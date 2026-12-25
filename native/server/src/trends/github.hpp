// Domain: usage-trends
#pragma once
//日ごとのコミットの数。画面が期間を切り替えるたびに GitHub へ聞かないよう、5 分だけ覚えておく
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "github/user_commits.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::trends {

//Thread-safety: thread-safe。GitHub の返事を待つ間は鍵を持たない
class GithubTrend {
public:
	GithubTrend(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop);

	//GitHub の返事を待つことがある
	[[nodiscard]] portus::Json read(double days);
	//リポごとの単位にして、8 つずつ聞く。取れないリポは飛ばして数える。1 つも取れなければ chains::Failure
	[[nodiscard]] portus::Json read_in_units(double days, chains::Step& step);

private:
	struct Remembered {
		std::int64_t at_ms = 0;
		portus::Json view;
	};

	//人かリポが決まっていなければ nullopt
	[[nodiscard]] std::optional<github::CommitQuery> query_for(double days, std::int64_t now_ms, runtime::StopFlag stop) const;
	[[nodiscard]] std::optional<portus::Json> recall(double days);
	void remember(double days, const portus::Json& view);

	db::SharedDatabase& database_;
	const EnvLookup env_;
	const runtime::StopFlag stop_;
	std::mutex mutex_;
	std::map<double, Remembered> remembered_;
};

}
