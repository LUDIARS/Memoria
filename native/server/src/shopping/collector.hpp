// Domain: shopping-search
#pragma once
//品を集める仕事の順番待ち。同時に動くのは 1 つだけで、毎日の一覧作りと、画面からの検索の両方がここを通る
#include <cstdint>
#include <functional>
#include <future>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "net/public_hop.hpp"

namespace memoria::server::shopping {

//同時に進める数を数える組と、その中の対象。一覧作りと検索は、どちらか 1 つだけが動く
inline constexpr const char* kLane = "shopping";
inline constexpr const char* kDealsTarget = "deals";
[[nodiscard]] inline std::string search_target(const std::string& query) { return "search:" + query; }

//Thread-safety: thread-safe。同じ語の search は、先に始まったものの結果を待つ
class Collector {
public:
	//network は、テストだけが変える
	Collector(db::SharedDatabase& database, chains::Ledger& chains, net::PublicNetwork network = {}) : database_(database), chains_(chains), network_(std::move(network)) {}

	//今日の一覧を作り直して DB に書く。ほかに動いていれば nullopt。どの店からも集められなければ std::runtime_error
	[[nodiscard]] std::optional<portus::Json> refresh();

	//いちばん安い品を探す。同じ語をもう探していれば、その結果を待って返す。ほかに動いていれば nullopt
	[[nodiscard]] std::optional<portus::Json> search(const std::string& query);

	//チェーンで始める。裏で動かす
	void start_refresh(const chains::WorkPtr& work);
	void start_search(const std::string& query, const chains::WorkPtr& work);

private:
	[[nodiscard]] portus::Json make_digest(chains::Step& step) const;
	[[nodiscard]] portus::Json find_cheapest(const std::string& query, chains::Step& step) const;
	//query は探す語。一覧作りなら無し
	[[nodiscard]] std::optional<portus::Json> run_alone(const std::optional<std::string>& query, const std::function<portus::Json()>& work);

	struct Running {
		std::optional<std::string> query;		//無ければ一覧作り
		std::shared_future<portus::Json> result;
	};

	db::SharedDatabase& database_;
	chains::Ledger& chains_;
	const net::PublicNetwork network_;
	std::mutex mutex_;
	std::optional<Running> running_;
};

//毎日の一覧をいま作るか。config は設定、latest は最後の一覧 (無ければ null)
[[nodiscard]] bool should_refresh(const portus::Json& config, const portus::Json& latest, std::int64_t now_ms, std::int64_t last_attempt_ms);

}
