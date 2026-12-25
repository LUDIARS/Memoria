// Domain: ai-hub
#pragma once
//外から来た文章の要約 (server/shared/text-summary.ts)。文章に仕込まれた指示が効いても何もできないように、
//道具・MCP・フックを全部切り、親の鍵や設定を渡さない専用の環境で動かす。1 分あたりの回数と同時の数にも上限を置く
#include <cstdint>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include <lapilli/process.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::llm {

struct TextSummaryRequest {
	std::string provider;		//claude・openai・gamma だけ。ほかは道具を切れないので断る
	std::string model;
	std::string bin;
	std::string base_url;
	std::string prompt;
	int timeout_ms = 0;
	runtime::StopFlag stop = {};		//この要約だけをやめる印。無ければ、本体が終わる印だけを見る
};

//1 分あたりの回数か、同時の数を超えた。時間を置けば通る
class BudgetExhausted : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};

//Thread-safety: thread-safe。同時に動かせる数を超えた分は断る
class TextSummarizer {
public:
	using Clock = std::function<std::int64_t()>;

	TextSummarizer(runtime::StopFlag stop, Clock now) : stop_(std::move(stop)), now_(std::move(now)) {}

	//env はこのプロセスの環境。要約専用の鍵 (MEMORIA_SUMMARY_*) をここから取る。失敗は std::exception、停止は runtime::Stopped
	[[nodiscard]] std::string run(const TextSummaryRequest& request, const lapilli::process::EnvList& env);

private:
	void acquire(const std::string& prompt);
	void release();

	runtime::StopFlag stop_;
	Clock now_;
	std::mutex mutex_;
	int active_ = 0;
	std::vector<std::int64_t> starts_;	//直近 1 分に始めた時刻
};

//要約の CLI に渡す引数と環境
[[nodiscard]] std::vector<std::string> text_summary_args(const std::string& model);
[[nodiscard]] lapilli::process::EnvList text_summary_environment(const lapilli::process::EnvList& source, const std::string& directory);

}
