// Domain: spending-log
#pragma once
//助言だけが使う、この端末の中の LLM (server/spending-log/local-llm.ts)。
//共通の llm::Runner は使わない。あちらは依頼文を Concordia へ写し、設定が無ければクラウドの CLI に頼むので、支出が端末の外へ出てしまう
#include <string>

#include "runtime/stop.hpp"

namespace memoria::server::spending_log {

struct LocalRequest {
	std::string base_url;
	std::string model;
	std::string system_prompt;
	std::string user_prompt;
};

struct LocalAnswer {
	std::string text;
	std::string provider_label;
};

//転送には従わない。失敗は std::exception で、その文に依頼文や返事の中身は入らない
[[nodiscard]] LocalAnswer ask_local_llm(const LocalRequest& request, const runtime::StopFlag& stop);

//設定を保存する前に、同じ条件で確かめる。違えば std::runtime_error
void require_local_llm_url(const std::string& written);

}
