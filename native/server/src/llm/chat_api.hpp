// Domain: ai-hub
#pragma once
//OpenAI と同じ形の /chat/completions に 1 往復する。api.openai.com と手元の LLM (Ollama など) の両方が使う
#include <optional>
#include <string>

#include "runtime/stop.hpp"

namespace memoria::server::llm {

struct ChatApiRequest {
	std::string label;			//失敗の文の頭 ("OpenAI" / "Gamma")
	std::string base_url;		//"/v1" まで
	std::string api_key;		//空なら Authorization を付けない
	std::string model;
	std::string prompt;
	std::optional<int> max_tokens;
	int timeout_ms = 0;
	runtime::StopFlag stop;
};

//返事の文。中身が無ければ空。2xx 以外と通信の失敗は std::runtime_error (文に鍵は入らない)、停止は runtime::Stopped
[[nodiscard]] std::string call_chat_api(const ChatApiRequest& request);

//末尾の "/" を除いた base_url + "/chat/completions"
[[nodiscard]] std::string chat_completions_url(std::string base_url);

}
