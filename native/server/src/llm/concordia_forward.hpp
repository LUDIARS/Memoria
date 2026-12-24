// Domain: ai-hub
#pragma once
//LLM への依頼と返事を、開発時に見られるように Concordia の会話へも流す (server/concordia-forward.ts)。
//MEMORIA_CONCORDIA_FORWARD=1 のときだけ。届かなくても本来の仕事には影響させない
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <portus/log.hpp>
#include <portus/thread_pool.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm {

struct ForwardedEvent {
	std::string_view kind;			//"llm-request" / "llm-response" / "llm-error"
	std::string_view task;
	std::string_view provider;
	std::string_view model;
	std::string_view text;			//依頼文・返事・失敗の文
	std::optional<long long> duration_ms;
};

//"[kind] task=… provider=… model=… duration=…ms\n本文の頭"
[[nodiscard]] std::string format_forwarded(const ForwardedEvent& event);

class ConcordiaForwarder {
public:
	ConcordiaForwarder(const EnvLookup& env, runtime::StopFlag stop, portus::Logger log);

	//送り終わるのを待たない。溜まりすぎたら捨てる
	void send(const ForwardedEvent& event);

private:
	std::string url_;
	std::string channel_;
	runtime::StopFlag stop_;
	portus::Logger log_;
	std::unique_ptr<portus::ThreadPool> sender_;	//流さない設定なら空
};

}
