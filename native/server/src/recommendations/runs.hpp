// Domain: daily-briefing
#pragma once
//おすすめを作る回の始まりと終わり (server/recommendations-ai.ts の inFlight)。同時に作るのは 1 つだけ
//  作る中身 (材料集めと LLM) は maker.hpp
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string_view>

#include "db/shared_database.hpp"

namespace memoria::server::recommendations {

//Thread-safety: thread-safe。launch は鍵の外で呼ぶので、その中から finished・fail を呼んでよい
class Runs {
public:
	//裏で作り始めて、すぐ戻る。結果か失敗を DB に書いたら finished(id) を呼ぶ。
	//取り消された回も止まらずに走り続けるので、DB には「まだ途中」の行にだけ書く
	using Launch = std::function<void(Runs&, std::int64_t id)>;

	Runs(db::SharedDatabase& database, Launch launch);
	Runs(const Runs&) = delete;
	Runs& operator=(const Runs&) = delete;

	[[nodiscard]] bool is_running();

	//作り始めた回の番号。もう作っている途中なら nullopt。replace なら、途中のものを取り消して始める
	std::optional<std::int64_t> start(bool replace);

	struct Cancelled {
		std::int64_t rows = 0;			//取り消した行の数。前の起動で残ったものも入る
		bool had_in_flight = false;		//この本体が作っている途中だったか
	};
	Cancelled cancel(std::string_view reason);

	void finished(std::int64_t id);
	//失敗を DB に書いて終える
	void fail(std::int64_t id, std::string_view error);

private:
	db::SharedDatabase& database_;
	const Launch launch_;
	std::mutex mutex_;		//DB の鍵より先に取る
	std::optional<std::int64_t> in_flight_;
};

}
