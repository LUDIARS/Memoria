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

//Thread-safety: thread-safe
class Runs {
public:
	//作り始める回の番号を受けて、その回をやめさせる口を返す。Runs の鍵の中で呼ぶので、待たず、Runs を呼び返さない
	using Begin = std::function<std::function<void()>(std::int64_t id)>;

	//前の起動が途中で終わって残した回は、ここで失敗にする
	explicit Runs(db::SharedDatabase& database);
	Runs(const Runs&) = delete;
	Runs& operator=(const Runs&) = delete;

	[[nodiscard]] bool is_running();

	//作り始めた回の番号。もう作っている途中なら nullopt。replace なら、途中のものを取り消して始める。
	//結果か失敗を DB に書いたら finished(id) を呼ぶ。やめさせる前に終わりかけた回もあるので、DB には「まだ途中」の行にだけ書く
	std::optional<std::int64_t> start(bool replace, const Begin& begin);

	struct Cancelled {
		std::int64_t rows = 0;			//取り消した行の数
		bool had_in_flight = false;		//この本体が作っている途中だったか
	};
	Cancelled cancel(std::string_view reason);
	//id の回だけを取り消す。もう終わったか、ほかの回に替わっていれば何もしない
	void withdraw(std::int64_t id, std::string_view reason);
	//id の回が、取り消されず、ほかの回にも替わっていない
	[[nodiscard]] bool is_current(std::int64_t id);
	//本体が終わるとき。途中の回をやめさせ、このあと始めた回もすぐにやめさせる
	void stop();

	void finished(std::int64_t id);
	//失敗を DB に書いて終える
	void fail(std::int64_t id, std::string_view error);

private:
	struct InFlight {
		std::int64_t id;
		std::function<void()> stop;
	};
	void abandon();		//mutex_ を持って呼ぶ

	db::SharedDatabase& database_;
	std::mutex mutex_;		//DB の鍵より先に取る
	std::optional<InFlight> in_flight_;
	bool is_stopping_ = false;
};

}
