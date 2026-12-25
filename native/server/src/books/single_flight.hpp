// Domain: books
#pragma once
//同じ仕事を重ねて動かさない (server/books/coordinator.ts)。画面からの依頼と週 1 度の巡回が重なっても、外へ 2 度聞かないため
#include <functional>
#include <future>
#include <mutex>
#include <optional>

#include <portus/json.hpp>

namespace memoria::server::books {

//Thread-safety: thread-safe。work の中から同じものを run_or_join しない (自分を待って止まる)
class SingleFlight {
public:
	using Work = std::function<portus::Json()>;

	//もう動いていれば、何もせず nullopt
	[[nodiscard]] std::optional<portus::Json> run_if_idle(const Work& work);
	//もう動いていれば、その結果を待って返す。待っていた仕事が取り消されたら std::runtime_error
	[[nodiscard]] portus::Json run_or_join(const Work& work);

private:
	//waits が偽で、もう動いていれば nullopt
	[[nodiscard]] std::optional<portus::Json> run(const Work& work, bool waits);

	std::mutex mutex_;
	std::optional<std::shared_future<portus::Json>> running_;
};

}
