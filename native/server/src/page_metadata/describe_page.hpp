// Domain: feed-ingestion
#pragma once
//ページを 1 つ取り、題名やリンクカードの材料を読んで、何のページかを LLM に聞く (server/page-metadata.ts)
#include <string>

#include "llm/runner.hpp"
#include "net/patience.hpp"
#include "net/public_hop.hpp"
#include "page_metadata/store.hpp"

namespace memoria::server::page_metadata {

struct Description {
	Patch patch;				//失敗の理由は error
	bool is_gone = false;		//行を残さない (次に開いたときにやり直せるように)
};

//失敗も Description で返す。本体が終わるための打ち切りだけが runtime::Stopped
[[nodiscard]] Description describe_page(const std::string& url, llm::Runner& llm, const net::CancelFlag& cancel, const net::PublicNetwork& network = {});

}
