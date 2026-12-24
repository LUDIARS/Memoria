// Domain: ai-hub
#pragma once
//LLM に 1 つ頼んで、返事の文を受け取る (server/llm.ts の runLlm)。日記や要約など、どの領域もここを通す
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <lapilli/process.hpp>
#include <portus/log.hpp>

#include "llm/catalog.hpp"
#include "llm/concordia_forward.hpp"
#include "llm/llm_config.hpp"
#include "llm/text_summary.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm {

struct Request {
	Task task;
	std::string prompt;
	//使わせる道具の名前 (Claude だけ)。書いたものだけを使わせる。文字だけの仕事は空にする
	std::vector<std::string> tools;
	int timeout_ms = 180'000;
	//この仕事だけを途中でやめる印。本体が終わるときにも立てること。無ければ RunnerOptions の stop だけを見る。要約 (Task::summarize) では使わない
	runtime::StopFlag stop = {};
};

struct RunnerOptions {
	std::function<Config()> config;								//頼むたびに読む
	std::function<lapilli::process::EnvList()> environment = lapilli::process::current_environment;
	std::string openai_base_url = "https://api.openai.com/v1";	//テストだけが変える
	runtime::StopFlag stop;
	portus::Logger log;
};

class Runner {
public:
	explicit Runner(RunnerOptions options);

	//返事が来るまで戻らない (待ち行列の仕事か HTTP のハンドラから呼ぶ。DB の鍵を持ったまま呼ばない)。どのスレッドから呼んでもよい。
	//失敗は std::exception、本体が終わるための打ち切りは runtime::Stopped (捕まえずに通す)。
	//「AI を使わない」に設定された仕事は空文字列
	[[nodiscard]] std::string run(const Request& request);

private:
	[[nodiscard]] std::string summarize(const Request& request, const Config& config, const lapilli::process::EnvList& env);
	[[nodiscard]] std::string dispatch(const Request& request, const Config& config, Provider provider, const std::string& model, lapilli::process::EnvList env) const;

	RunnerOptions options_;
	TextSummarizer summarizer_;
	ConcordiaForwarder forwarder_;
};

}
