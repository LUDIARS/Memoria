// Domain: environment-sensing
#pragma once
//今日の雨のまとめを作る所。画面・朝の知らせ・チェーンの、どこから頼まれてもここを通る
#include <cstdint>
#include <mutex>
#include <optional>

#include <portus/json.hpp>

#include "chains/ledger.hpp"
#include "weather/briefing.hpp"
#include "weather/deps.hpp"

namespace memoria::server::weather {

//同時に進める数を数える組と、その中の対象
inline constexpr const char* kBriefingLane = "weather-briefing";
inline constexpr const char* kBriefingTarget = "today";

//Thread-safety: thread-safe
class BriefingMaker {
public:
	BriefingMaker(WeatherDeps deps, chains::Ledger& chains) : deps_(std::move(deps)), chains_(chains) {}

	//今の口。いつも作り直す。予報が取れない場所も、そのまま判断する (Node 版と同じ)
	[[nodiscard]] Briefing make_now() { return make({ .needs_answer = false }); }
	//朝の知らせ。予報が取れない場所は外す
	[[nodiscard]] Briefing make_checked() { return make({ .needs_answer = true }); }
	//チェーンで始める。少し前に作ったものがあれば、作らずにそれを返す (is_forced なら作り直す)
	void start(bool is_forced, const chains::WorkPtr& work);

private:
	struct Made {
		std::int64_t at_ms = 0;
		Briefing briefing;
	};

	[[nodiscard]] Briefing make(BriefingPlan plan);
	[[nodiscard]] std::optional<Made> recent();
	//欠けた場所のあるものは覚えない
	Made remember(std::int64_t at_ms, Briefing briefing);

	const WeatherDeps deps_;
	chains::Ledger& chains_;
	std::mutex mutex_;
	std::optional<Made> last_;
};

}
