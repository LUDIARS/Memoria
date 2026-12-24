// Domain: release-watch
#pragma once
//更新の一覧を作り直す。画面からの更新と毎日の巡回が重ならないように、同時に動くのは 1 つだけ
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "release_watch/fetch_releases.hpp"

namespace memoria::server::release_watch {

//Thread-safety: thread-safe。重ねて呼ばれた refresh は、待たずに nullopt を返す
class Collector {
public:
	Collector(db::SharedDatabase& database, FetchDeps deps) : database_(database), deps_(std::move(deps)) {}

	//一覧を作って DB に書く。only_source があれば、その相手だけを調べ、ほかは前のまま残す。もう動いていれば nullopt。
	//相手ごとの失敗は一覧に残る。設定が読めなければ std::runtime_error、停止は runtime::Stopped
	[[nodiscard]] std::optional<portus::Json> refresh(const std::optional<std::string>& only_source = std::nullopt);

	[[nodiscard]] bool is_busy() const { return is_busy_; }

private:
	[[nodiscard]] portus::Json make_digest(const std::optional<std::string>& only_source) const;
	[[nodiscard]] portus::Json check_source(const Source& source, std::size_t limit, const portus::Json& previous, const std::string& now) const;
	[[nodiscard]] portus::Json read_entries(const Source& source, const std::vector<Release>& releases, const portus::Json& previous, const std::string& now, std::string& failures) const;

	db::SharedDatabase& database_;
	const FetchDeps deps_;
	std::atomic<bool> is_busy_ = false;
};

//いま巡回するか。config は設定、latest は最後の一覧 (無ければ null)。失敗したら 30 分あける
[[nodiscard]] bool should_refresh(const portus::Json& config, const portus::Json& latest, std::int64_t now_ms, std::int64_t last_attempt_ms);

}
