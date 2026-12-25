// Domain: release-watch
#pragma once
//更新の一覧を作り直す。画面からの更新と毎日の巡回が重ならないように、同時に動くのは 1 つだけ
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "release_watch/fetch_releases.hpp"

namespace memoria::server::release_watch {

//同時に進める数を数える組。対象は相手の id か kEverySource
inline constexpr const char* kLane = "release-watch";
inline constexpr const char* kEverySource = "every source";		//空白は id に使えないので、相手とは重ならない

//Thread-safety: thread-safe。重ねて呼ばれた refresh は、待たずに nullopt を返す
class Collector {
public:
	Collector(db::SharedDatabase& database, chains::Ledger& chains, FetchDeps deps) : database_(database), chains_(chains), deps_(std::move(deps)) {}

	//一覧を作って DB に書く。only_source があれば、その相手だけを調べ、ほかは前のまま残す。もう動いていれば nullopt。
	//相手と版は 1 つずつ調べ、済んだものから書いていく。相手ごとの失敗は一覧に残る。設定が読めなければ std::runtime_error、停止は runtime::Stopped
	[[nodiscard]] std::optional<portus::Json> refresh(const std::optional<std::string>& only_source = std::nullopt);
	//チェーンで始める。裏で、4 つの相手を並べて調べる
	void start(const std::optional<std::string>& only_source, const chains::WorkPtr& work);

	[[nodiscard]] bool is_busy() const { return is_busy_; }

private:
	class Round;

	//前の回が動いていれば nullopt
	[[nodiscard]] std::optional<portus::Json> run_alone(const std::function<portus::Json()>& body);
	//書いた一覧を digest に入れ、チェーンの答え (数だけ) を返す
	[[nodiscard]] portus::Json make_digest(const std::optional<std::string>& only_source, std::size_t at_once, chains::Step& step, portus::Json& digest) const;

	db::SharedDatabase& database_;
	chains::Ledger& chains_;
	const FetchDeps deps_;
	std::atomic<bool> is_busy_ = false;
};

//いま巡回するか。config は設定、latest は最後の一覧 (無ければ null)。失敗したら 30 分あける
[[nodiscard]] bool should_refresh(const portus::Json& config, const portus::Json& latest, std::int64_t now_ms, std::int64_t last_attempt_ms);

}
